# Credits

## SCServo_Linux (Feetech servo SDK)

- **Location:** `third_party/SCServo_Linux` (git submodule)
- **Source:** https://github.com/adityakamath/SCServo_Linux
- **Pinned commit:** `25e86a8`
- **Author:** Aditya Kamath (Kamath Robotics). A fork of Feetech's official
  [FTServo_Linux SDK](https://gitee.com/ftservo/FTServo_Linux), with English documentation,
  more examples, and code-quality fixes.
- **License:** MIT. Copyright (c) 2024 FTServo, (c) 2025 Aditya Kamath. See
  `third_party/SCServo_Linux/LICENSE`.

Used unmodified, for serial communication with the arm's STS3215 servos: opening the port,
sync read of position and speed, sync write of goal positions, and torque enable. It is built
as a static library through `add_subdirectory` in this package's `CMakeLists.txt`.

Clone this repo with `--recurse-submodules` (or run `git submodule update --init` in an
existing clone), or this folder will be empty and the build will fail.
