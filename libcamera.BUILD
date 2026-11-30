load("@rules_cc//cc:defs.bzl", "cc_library")

# System libcamera (libcamera-dev) from the build machine's /usr.
cc_library(
    name = "libcamera",
    hdrs = glob(["include/libcamera/**/*.h"]),
    includes = ["include/libcamera"],
    linkopts = [
        "-lcamera",
        "-lcamera-base",
    ],
    visibility = ["//visibility:public"],
)
