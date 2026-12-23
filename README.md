# SO-101 Vision-Guided Manipulation

Vision-guided manipulation on a LeRobot SO-101 arm, built on ROS 2 Jazzy with a custom C++ `ros2_control` hardware interface.

![A joint trajectory command moving the real SO-101 arm, with RViz following along](docs/media/trajectory.gif)

*A `joint_trajectory_controller` command driving the real arm through my C++ hardware interface.*

> **Status:** Milestone 1 (hardware bring-up) is done (`v0.1.0`): a ROS 2 trajectory command moves the real arm through my C++ driver, and RViz mirrors the arm when it's moved by hand. Milestone 2 adds a Gazebo twin: one launch flag (`mode:=mock|sim|real`) picks fake hardware, Gazebo, or the real arm, with the same controllers and commands.

## What's here

```
controller (joint_trajectory_controller)
        │  position commands (rad)
        ▼
ros2_control controller manager
        │
        ▼
SO101Hardware  ← custom C++ SystemInterface plugin (so101_hardware)
        │  rad ↔ servo ticks, clamped to URDF joint limits
        ▼
Feetech STS3215 servos over USB serial (sync read / sync write)
```

<img src="docs/media/mirror.gif" alt="Moving the real arm by hand while the RViz model mirrors it" width="480">

*Moving the arm by hand with torque off: the C++ hardware interface's `read()` syncs servo positions, converts them to radians, and RViz mirrors the arm.*

| Package             | What it does                                                                                                                                                              |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `so101_description` | URDF/xacro, meshes, RViz config, and a `<ros2_control>` block with a `mode` switch (mock, sim, or real)                                                                         |
| `so101_hardware`    | The C++ hardware interface: reads servo positions, writes goal positions, converts ticks ↔ radians, clamps commands to joint limits. Includes gtests for the conversions. |
| `so101_bringup`     | `bringup.launch.py` and `controllers.yaml`: starts the controller manager (or Gazebo in sim), controllers, and RViz                                                                          |
| `so101_tools`       | Python joint-state mirror node used during calibration                                                                                                                    |

## Quickstart

### Prerequisites

- Ubuntu 24.04 with [ROS 2 Jazzy](https://docs.ros.org/en/jazzy/Installation.html)
- For the real arm: an SO-101 already calibrated with LeRobot (its homing offsets live in the servos), connected over USB

### Build

```bash
mkdir -p ~/so101_ws/src && cd ~/so101_ws/src
git clone --recurse-submodules https://github.com/YovanHirales/so-arm101_project.git so-arm101
cd ~/so101_ws
source /opt/ros/jazzy/setup.bash
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install
source install/setup.bash
```

`--recurse-submodules` pulls in the Feetech servo SDK (`so101_hardware/third_party/SCServo_Linux`). If you already cloned without it, run `git submodule update --init`.

### Run without the arm

Two options, both driven by the same controllers and commands as the real arm:

```bash
ros2 launch so101_bringup bringup.launch.py            # mock hardware: commands are echoed back, RViz only
ros2 launch so101_bringup bringup.launch.py mode:=sim  # Gazebo Harmonic physics simulation + RViz
```

In sim, Gazebo's `gz_ros2_control` plugin runs the controller manager instead of `ros2_control_node`, and the arm is fixed to the world. Add `gz_args:="-r -s empty.sdf"` for a headless Gazebo, or `rviz:=false` to skip RViz.

In a second terminal (sourced), send a trajectory:

```bash
ros2 topic pub --once -w 1 /joint_trajectory_controller/joint_trajectory trajectory_msgs/msg/JointTrajectory "{joint_names: [shoulder_pan, shoulder_lift, elbow_flex, wrist_flex, wrist_roll, gripper], points: [{positions: [0.5, 0.0, 0.5, 0.5, 0.0, 0.5], time_from_start: {sec: 3}}]}"
```

The arm (in RViz, and in Gazebo for `mode:=sim`) should move to the new pose over 3 seconds.

### Run on the real arm

1. Give your user access to the serial port (log out and back in afterward):
   ```bash
   sudo usermod -aG dialout $USER
   ```
2. Find the arm's serial port (usually `/dev/ttyACM0`):
   ```bash
   ls /dev/ttyACM*
   ```
3. Launch with the real hardware, passing your port (it defaults to `/dev/ttyACM0`):
   ```bash
   ros2 launch so101_bringup bringup.launch.py mode:=real port:=/dev/ttyACM0
   ```
   On startup the driver reads the arm's current pose and holds it, so the arm doesn't jump.

> **Before sending commands to the real arm,** read its current pose with `ros2 topic echo --once /joint_states` and build your command from those values, changing one joint a small amount with a slow `time_from_start`. A pose like the simulation example above can swing a folded arm into the table. Commands past the URDF joint limits are clamped by the driver.

Stopping the launch (Ctrl+C) turns servo torque off, so **support the arm** first.

### Run the tests

```bash
colcon build --packages-select so101_hardware
./build/so101_hardware/test_conversions
```

## Docs

- [DEVLOG.md](DEVLOG.md): dated notes on what I built, what broke, and how I fixed it
- [docs/calibration.md](docs/calibration.md): tick ↔ radian conversion, homing offsets, and why some URDF limits were changed

## Credits

- URDF and meshes: [TheRobotStudio/SO-ARM100](https://github.com/TheRobotStudio/SO-ARM100) (see `so101_description/CREDITS.md`)
- Feetech servo SDK: [adityakamath/SCServo_Linux](https://github.com/adityakamath/SCServo_Linux), MIT (see `so101_hardware/CREDITS.md`)

## License

Apache-2.0. See [LICENSE](LICENSE).
