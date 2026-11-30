// Captures one frame from the first libcamera camera and saves it as a PPM.
//
// Usage: sencam_capture --output <path.ppm>

#include <libcamera/libcamera.h>
#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ppm.h"

namespace {

constexpr std::chrono::seconds kFrameTimeout(5);

// Runs a function when it goes out of scope.
class ScopeExit {
 public:
  explicit ScopeExit(std::function<void()> function)
      : function_(std::move(function)) {}
  ScopeExit(const ScopeExit&) = delete;
  ScopeExit& operator=(const ScopeExit&) = delete;
  ~ScopeExit() { function_(); }

 private:
  std::function<void()> function_;
};

// Hands completed requests from libcamera's thread to the main thread. The
// callback only records the request; all real work happens on the main thread.
// At most one request is outstanding at a time.
class RequestWaiter {
 public:
  void OnRequestCompleted(libcamera::Request* request) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      completed_ = request;
    }
    condition_.notify_one();
  }

  // Returns the next completed request, or nullptr on timeout.
  libcamera::Request* Wait(std::chrono::seconds timeout) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (!condition_.wait_for(lock, timeout,
                             [this] { return completed_ != nullptr; })) {
      return nullptr;
    }
    return std::exchange(completed_, nullptr);
  }

 private:
  std::mutex mutex_;
  std::condition_variable condition_;
  libcamera::Request* completed_ = nullptr;
};

// Maps the frame's pixel data and writes it as a PPM. libcamera's BGR888 is
// stored in memory as R,G,B bytes, which is the PPM layout.
bool SaveFrame(const libcamera::StreamConfiguration& config,
               const libcamera::FrameBuffer& buffer, const std::string& path) {
  if (buffer.planes().size() != 1 || buffer.metadata().planes().size() != 1) {
    std::cerr << "Unexpected plane count: " << buffer.planes().size()
              << " buffer, " << buffer.metadata().planes().size()
              << " metadata\n";
    return false;
  }
  const libcamera::FrameBuffer::Plane& plane = buffer.planes()[0];
  const size_t offset = plane.offset;
  const size_t length = plane.length;
  if (length > std::numeric_limits<size_t>::max() - offset) {
    std::cerr << "Frame buffer plane is too large\n";
    return false;
  }
  const size_t map_length = offset + length;
  void* map =
      mmap(nullptr, map_length, PROT_READ, MAP_SHARED, plane.fd.get(), 0);
  if (map == MAP_FAILED) {
    std::cerr << "Cannot map frame buffer: " << std::strerror(errno) << "\n";
    return false;
  }
  ScopeExit unmap([&] { munmap(map, map_length); });

  // The CPU must be told it is reading data written by the device.
  dma_buf_sync sync = {.flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ};
  if (ioctl(plane.fd.get(), DMA_BUF_IOCTL_SYNC, &sync) != 0) {
    std::cerr << "Cannot sync frame buffer: " << std::strerror(errno) << "\n";
    return false;
  }
  ScopeExit end_sync([&] {
    dma_buf_sync end = {.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ};
    ioctl(plane.fd.get(), DMA_BUF_IOCTL_SYNC, &end);
  });

  const size_t used =
      std::min<size_t>(buffer.metadata().planes()[0].bytesused, length);
  const uint8_t* data = static_cast<const uint8_t*>(map) + offset;
  return sencam::WritePpm(path, config.size.width, config.size.height,
                          config.stride, std::span<const uint8_t>(data, used));
}

// Returns true if a frame was saved. Every acquired resource is released on
// every return path by the guards below, in reverse order of acquisition.
bool Capture(const std::string& path) {
  libcamera::CameraManager manager;
  int ret = manager.start();
  if (ret != 0) {
    std::cerr << "Cannot start camera manager: " << std::strerror(-ret) << "\n";
    return false;
  }
  ScopeExit stop_manager([&] { manager.stop(); });

  std::vector<std::shared_ptr<libcamera::Camera>> cameras = manager.cameras();
  if (cameras.empty()) {
    std::cerr << "No camera detected\n";
    return false;
  }
  std::shared_ptr<libcamera::Camera> camera = cameras[0];
  std::cout << "Camera: " << camera->id() << " (model "
            << camera->properties()
                   .get(libcamera::properties::Model)
                   .value_or("unknown")
            << ")\n";

  ret = camera->acquire();
  if (ret != 0) {
    std::cerr << "Cannot acquire camera (in use by another process?): "
              << std::strerror(-ret) << "\n";
    return false;
  }
  ScopeExit release_camera([&] { camera->release(); });

  std::unique_ptr<libcamera::CameraConfiguration> config =
      camera->generateConfiguration({libcamera::StreamRole::StillCapture});
  if (config == nullptr || config->empty()) {
    std::cerr << "Cannot generate a capture configuration\n";
    return false;
  }
  config->at(0).pixelFormat = libcamera::formats::BGR888;
  if (config->validate() == libcamera::CameraConfiguration::Invalid ||
      config->at(0).pixelFormat != libcamera::formats::BGR888) {
    std::cerr << "Camera does not support BGR888 capture; configuration is "
              << config->at(0).toString() << "\n";
    return false;
  }
  ret = camera->configure(config.get());
  if (ret != 0) {
    std::cerr << "Cannot configure camera: " << std::strerror(-ret) << "\n";
    return false;
  }
  const libcamera::StreamConfiguration& stream_config = config->at(0);
  libcamera::Stream* stream = stream_config.stream();
  std::cout << "Capturing " << stream_config.toString() << "\n";

  libcamera::FrameBufferAllocator allocator(camera);
  if (allocator.allocate(stream) <= 0) {
    std::cerr << "Cannot allocate frame buffers\n";
    return false;
  }
  libcamera::FrameBuffer* buffer = allocator.buffers(stream)[0].get();

  std::unique_ptr<libcamera::Request> request = camera->createRequest();
  if (request == nullptr || request->addBuffer(stream, buffer) != 0) {
    std::cerr << "Cannot create capture request\n";
    return false;
  }

  RequestWaiter waiter;
  camera->requestCompleted.connect(&waiter, &RequestWaiter::OnRequestCompleted);
  ScopeExit disconnect([&] { camera->requestCompleted.disconnect(&waiter); });

  // libcamera only accepts requests while the camera is running.
  ret = camera->start();
  if (ret != 0) {
    std::cerr << "Cannot start camera: " << std::strerror(-ret) << "\n";
    return false;
  }
  ScopeExit stop_camera([&] { camera->stop(); });

  ret = camera->queueRequest(request.get());
  if (ret != 0) {
    std::cerr << "Cannot queue request: " << std::strerror(-ret) << "\n";
    return false;
  }
  if (waiter.Wait(kFrameTimeout) == nullptr) {
    std::cerr << "Timed out waiting for a frame\n";
    return false;
  }
  if (request->status() != libcamera::Request::RequestComplete ||
      buffer->metadata().status != libcamera::FrameMetadata::FrameSuccess) {
    std::cerr << "Capture failed (request status "
              << static_cast<int>(request->status()) << ", frame status "
              << static_cast<int>(buffer->metadata().status) << ")\n";
    return false;
  }

  if (!SaveFrame(stream_config, *buffer, path)) return false;
  std::cout << "Saved " << path << "\n";
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3 || std::string(argv[1]) != "--output") {
    std::cerr << "Usage: " << argv[0] << " --output <path.ppm>\n";
    return 2;
  }
  return Capture(argv[2]) ? 0 : 1;
}
