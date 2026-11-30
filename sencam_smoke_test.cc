#include <cstdlib>
#include <fstream>
#include <sstream>

#include "gtest/gtest.h"

namespace {

// Checks the output of sencam, which Bazel produces by running the binary.
TEST(SencamSmokeTest, PrintsStartupMessage) {
  const char* path = std::getenv("SENCAM_OUTPUT");
  ASSERT_NE(path, nullptr);
  std::ifstream file(path);
  ASSERT_TRUE(file.is_open());
  std::stringstream output;
  output << file.rdbuf();
  EXPECT_EQ(output.str(), "SenCam starting\n");
}

}  // namespace
