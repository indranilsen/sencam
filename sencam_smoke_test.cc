#include <cstdio>
#include <string>

#include "gtest/gtest.h"

namespace {

std::string* sencam_path = nullptr;

TEST(SencamSmokeTest, PrintsStartupMessageAndExitsSuccessfully) {
  FILE* pipe = popen(sencam_path->c_str(), "r");
  ASSERT_NE(pipe, nullptr);
  std::string output;
  char buffer[128];
  while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
    output += buffer;
  }
  EXPECT_EQ(pclose(pipe), 0);
  EXPECT_EQ(output, "SenCam starting\n");
}

}  // namespace

int main(int argc, char** argv) {
  testing::InitGoogleTest(&argc, argv);
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s <path to sencam binary>\n", argv[0]);
    return 2;
  }
  sencam_path = new std::string(argv[1]);
  return RUN_ALL_TESTS();
}
