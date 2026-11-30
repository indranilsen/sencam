#ifndef SENCAM_PPM_H_
#define SENCAM_PPM_H_

#include <cstdint>
#include <span>
#include <string>

namespace sencam {

// Writes `pixels`, packed 8-bit R,G,B rows of `width` pixels each separated by
// `stride` bytes, to `path` as a binary PPM (P6) image. Refuses to overwrite an
// existing file. Returns false and prints a diagnostic to stderr on failure; a
// file created by this call is removed if writing fails.
bool WritePpm(const std::string& path, int width, int height, int stride,
              std::span<const uint8_t> pixels);

}  // namespace sencam

#endif  // SENCAM_PPM_H_
