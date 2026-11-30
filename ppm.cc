#include "ppm.h"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <limits>
#include <span>
#include <string>

namespace sencam {

namespace {

// Returns true if `pixels_size` bytes hold `height` rows of `row_bytes` bytes
// spaced `stride` bytes apart. Callers must pass width > 0 and height > 0.
bool GeometryFits(size_t row_bytes, size_t height, size_t stride,
                  size_t pixels_size) {
  if (stride < row_bytes) return false;
  const size_t max = std::numeric_limits<size_t>::max();
  if (height > 1 && stride > (max - row_bytes) / (height - 1)) return false;
  return pixels_size >= stride * (height - 1) + row_bytes;
}

}  // namespace

bool WritePpm(const std::string& path, int width, int height, int stride,
              std::span<const uint8_t> pixels) {
  if (width <= 0 || height <= 0 || stride <= 0 ||
      static_cast<size_t>(width) > std::numeric_limits<size_t>::max() / 3 ||
      !GeometryFits(static_cast<size_t>(width) * 3, static_cast<size_t>(height),
                    static_cast<size_t>(stride), pixels.size())) {
    std::cerr << "Invalid image geometry: " << width << "x" << height
              << ", stride " << stride << ", " << pixels.size() << " bytes\n";
    return false;
  }
  const size_t row_bytes = static_cast<size_t>(width) * 3;

  // "x" makes fopen fail if the file already exists, so we never overwrite and
  // only ever remove a file we created.
  std::FILE* file = std::fopen(path.c_str(), "wbx");
  if (file == nullptr) {
    std::cerr << "Cannot create " << path << ": " << std::strerror(errno)
              << "\n";
    return false;
  }
  bool ok = std::fprintf(file, "P6\n%d %d\n255\n", width, height) > 0;
  for (int y = 0; ok && y < height; ++y) {
    const uint8_t* row = pixels.data() + static_cast<size_t>(y) * stride;
    ok = std::fwrite(row, 1, row_bytes, file) == row_bytes;
  }
  ok = (std::fclose(file) == 0) && ok;
  if (!ok) {
    std::cerr << "Failed writing " << path << "\n";
    std::remove(path.c_str());
    return false;
  }
  return true;
}

}  // namespace sencam
