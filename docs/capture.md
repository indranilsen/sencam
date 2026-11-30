# Native frame capture

`sencam_capture` uses libcamera directly to capture one frame from the first
camera and save it as a binary PPM (P6) image: 8-bit R,G,B, no alpha, rows
packed without padding, at the camera's default still-capture resolution. It
captures exactly one frame, so the first frame may be poorly exposed. It
refuses to overwrite an existing output file.

```
sencam_capture --output /tmp/frame.ppm
```

Exit status is 0 on success, 1 on a camera or capture error (for example "No
camera detected" or the output file exists), and 2 on bad arguments.

## Build and verify on the Raspberry Pi

The target needs the Pi's own libcamera, so it is excluded from `bazel build
//...` and must be built on the Pi:

```
sudo apt install libcamera-dev g++
bazel build //:sencam_capture
```

Stop any other process using the camera (for example `rpicam-*`), then:

```
./bazel-bin/sencam_capture --output /tmp/frame.ppm
echo "exit status: $?"
head -c 20 /tmp/frame.ppm | head -n 2   # P6 and "<width> <height>"
ls -l /tmp/frame.ppm                    # 15 + width * height * 3 bytes or so
```

View the image by copying it to your computer, for example
`scp isen@rpi3b.local:/tmp/frame.ppm .` then `open frame.ppm`. Check that the
colors look right (a red/blue swap means the pixel format assumption is wrong).
