#include "ppm.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace sencam {
namespace {

std::string ReadFile(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file),
                     std::istreambuf_iterator<char>());
}

std::string TempPath(const std::string& name) {
  return std::string(std::getenv("TEST_TMPDIR")) + "/" + name;
}

TEST(WritePpmTest, DropsStridePaddingFromEachRow) {
  // 2x2 image with 2 bytes of padding per row (stride 8, row bytes 6).
  const std::vector<uint8_t> pixels = {1, 2, 3, 4,  5,  6,  0xEE, 0xEE,
                                       7, 8, 9, 10, 11, 12, 0xEE, 0xEE};
  const std::string path = TempPath("padded.ppm");

  ASSERT_TRUE(WritePpm(path, 2, 2, 8, pixels));

  EXPECT_EQ(ReadFile(path), std::string("P6\n2 2\n255\n") +
                                "\x01\x02\x03\x04\x05\x06" +
                                "\x07\x08\x09\x0a\x0b\x0c");
}

TEST(WritePpmTest, RejectsBufferTooSmallForGeometry) {
  const std::vector<uint8_t> pixels(8 + 5);  // One byte short of 2 rows.
  const std::string path = TempPath("short.ppm");

  EXPECT_FALSE(WritePpm(path, 2, 2, 8, pixels));
  EXPECT_FALSE(std::ifstream(path).good());
}

TEST(WritePpmTest, RejectsNonPositiveDimensionsAndBadStride) {
  const std::vector<uint8_t> pixels(64);
  const std::string path = TempPath("bad_geometry.ppm");

  EXPECT_FALSE(WritePpm(path, 0, 2, 6, pixels));
  EXPECT_FALSE(WritePpm(path, 2, 0, 6, pixels));
  EXPECT_FALSE(WritePpm(path, -2, 2, 6, pixels));
  EXPECT_FALSE(WritePpm(path, 2, 2, 5, pixels));  // Stride below row size.
  EXPECT_FALSE(WritePpm(path, 2, 2, -6, pixels));
  EXPECT_FALSE(std::ifstream(path).good());
}

TEST(WritePpmTest, RejectsHugeStrideAndHeight) {
  const std::vector<uint8_t> pixels(64);
  const std::string path = TempPath("overflow.ppm");

  // Huge stride and height must be rejected without reading out of bounds.
  EXPECT_FALSE(WritePpm(path, 1, std::numeric_limits<int>::max(),
                        std::numeric_limits<int>::max(), pixels));
  EXPECT_FALSE(std::ifstream(path).good());
}

TEST(WritePpmTest, RefusesToOverwriteExistingFile) {
  const std::vector<uint8_t> pixels(6, 9);
  const std::string path = TempPath("existing.ppm");
  ASSERT_TRUE(WritePpm(path, 2, 1, 6, pixels));
  const std::string original = ReadFile(path);

  EXPECT_FALSE(WritePpm(path, 1, 1, 3, pixels));

  EXPECT_EQ(ReadFile(path), original);
}

TEST(WritePpmTest, FailsWhenOutputCannotBeCreated) {
  const std::vector<uint8_t> pixels(6);

  EXPECT_FALSE(WritePpm(TempPath("missing_dir/out.ppm"), 2, 1, 6, pixels));
}

}  // namespace
}  // namespace sencam
