# Dev log

Dated entries: what I did, what broke, the fix.

11/3/26:

Updated .urdf file to use correct project directories. Originally updated the paths to be relative file paths but RViz couldnt find the mesh files. Fixed this by using ROS package:// path.

Created launch file that runs robot_state_publisher, robot_joint_publisher_gui, and rviz.

Rviz sucessfully displays the robot and the joint sliders correctly adjust the joints. When centering every joint at 0, the robot looks correct with a small exception. Gripper at 0 rad is almost closed but not fully. URDF range is −10deg to 100deg, so closed is at the lower limit. LeRobot uses 0–100 for the gripper. Check in issue 2.

Elbow flex goes too far at 1.69 rad and model collapses into itself but is fine at -1.69 rad. This is based off of rviz visuals only. More testing will be done in issue 2.

11/4/26

I need to use feetech-servo-sdk python library which can't be installed with rosdep. To get this working I had to use a venv which also contains the system packages that ros depends on. The venv is in the project root (~/Robotics/so-arm101_ws/.venv). In order for colcon to build using this python we first have to source our system ros, then the venv, then run the command 'python -m colcon build --symlink-install', then source the ws. TODO: Add this info in project quickstart README.

11/5/26

Today I learned a bit about hardware. I learned that my servos are connected to eachother via one wire, from one servo to the other (daisy chaining). The way the servos communicate is via packets and registers. Registers are essentially different memory addresses that hold some information about the respective servo, ie: torque enable, current position, or current speed. Each of these registers has a different memory address, size, and is either stored in RAM or in persistent memory (EEPROM Register). The table defining all of these registers is called the memory table.

HIWORD and LOWORD are the top and bottom halves of a word which is a string of bits, ie: LOWORD of a 4 byte word gives us the bottom half of data. This is useful when data you need is stored sequentially in the memory.

Baudrate tells us how how fast bits are sent over the serial wire. In this case it is defined as bits per second.

11/18/26

I learned how to use the sdk example code to read the servos raw positions. I then adapted the code to work inside the mirror node. The JointState msg uses radians and rad / s for its values. I converted each raw tick value by googling the conversion. Initially I created my own names for the name field in JointState but realized that that was wrong and looked at the urdf for each proper joint name. I also learned about signs being important for the direction of the joints movement but in this case every sign is just +1.

I also learned about homing offsets and how the arms calibration is done to figure out each joints 0 (middle position) and min / max range of motion values. I looked at the calibration json file to check my joints actual limits and compared them to the urdf. All of the urdf limits except the elbow were slightly smaller than the actual range which is okay. However the elbow's urdf limit went beyond the actual so i tightened it. This explains the issue from 11/3/26 where the slider allowed the rviz model to collide into itself.

11/20/26

RECAP
We start with our physical robot, a description of our robot (urdf), and a way to display the robot in rviz using that description. The URDF describes the robot's links, joints, and joint limits. The first step was displaying the robot in rviz and using the ros2 joint state gui and robot state publisher to move the robot in rviz using the gui (display.launch.py).

Next was reading the robot's state from the physical robot and mirroring it in rviz rather than reading joint positions from the joint state gui (fake joint positions). This invloved using the feetch servo sdk to read each joint state and converting the raw ticks (position) to something the robot state publisher can understand, radians. To convert to radians we had to understand how the robot was originally calibrated using lerobot's calibration script. This script had me position each joint manually to a center position and found what each servo's homing offset is and wrote it to the respective servo's EEPROM. The homing offset is used to set the middle position of each joint to 2047 (ticks). We then compared the robot's actual joint limits to the URDF's joint limits to ensure a planner using the urdf wont command past the real hardstops to avoid damaging the servos.

Current
The next step is to create a way for a controller to talk to a hardware driver to actually move the virtual robot. To do this we use ros2_control. This ros2 framework acts as a controller manager or a bridge between our controller and our driver. The controller tells the robot how it should move, and the driver talks to the actual servos to reach our desired position.

Problems

1. I ran into an issue with the ros2_control block. I defined it in a separate file but forgot to import into the main .xacro file. I fixed this by simply adding <xacro:include file=''> tag at the bottom of the main .urdf.xacro file.

11/24/26
For step 4 of the milestone, the goal is the write the hardware plugin to replace the current mock hardware for the controller manager. I am writing it in C++ to practice my C skills. I wrote some simple scripts using the sdk to read the servo positions just like the test script in python. I also wrote a simple write script to first center the robot and then when i exit the program, the robot returns to a safe position and turns torque off.

Problems

1. The main issue i ran into invloved the torque and returning to safe postion when exiting the program. The first problem was that the torque was enabled after exiting the program, not allowing me to manually move the robot back to any position. Then I learned how to disable torque using a simple method included in the sdk and added it to the eend of the program. The next issue was that after exiting, the robot was in the center position, and when the torque was turned off, it would just drop in place because it was extended out. To solve this I needed to move the robot back to safe postion. I recorded the servo positions while it was in a safe postion to get my baseline of safe position. Then before disabling the torque, I added a write to robot to move to safe position. The problem with this was that the write function would send the packet to the servos and return before the robot finished moving. As a result, the robot would just start to move to its safe position and then would drop from torque being disabled and the program exiting. To solve this last problem I used an included method to read whether each servo was still moving. I then added a loop to continue running until each servo finished moving.

12/1/26

The plugin's read() works: RViz follows the real arm when I move it by hand, through my C++ hardware interface and ros2_control (mode:=real).

TODO: write these up
- Getting the empty plugin to load: CMake add_library(SHARED), the pluginlib XML, the xacro mode:=real plugin line, and the SCServo.hpp vs .h include typo.
- ID[] = {...} works for a local array but not as a class member; switched to std::vector, which can be assigned in on_init.
- Integer division bug in ticks_to_radians: int / int in C++ drops the decimal, so every joint read 0 rad (Python's / doesn't do this).
- radians_to_ticks used the inverted factor (2π/4096 instead of 4096/2π).
- std::numbers::pi needs C++20; decided to switch the package from C++17 to C++20.
- read() set every joint to the last servo's (gripper's) position, because the set_state loop ran after the servo loop. Fixed by setting each joint's state inside the loop, mapping servo i to info_.joints[i].
- Lifecycle: on_init (config only), on_configure (open port), on_activate (torque on), on_deactivate (torque off), on_cleanup (close port), and why each step goes where it does.
- Intermittent segfault on launch: the stack trace pointed to SCS::syncReadBegin() in on_configure. The SDK's constructors never initialize syncReadRxBuff, and syncReadBegin() delete[]s it, so it freed a garbage pointer. My test programs never crashed because there sm_st was a global (zero-initialized), while in the plugin it's a class member (leftover memory), which is also why it only crashed sometimes. Fixed by setting syncReadRxBuff = nullptr and syncReadRxBuffMax = 0 at the top of on_init. (Report it upstream to SCServo_Linux.)
- Launch hung on Ctrl+C and had to be force-killed: the on_deactivate wait loop had no timeout, so ReadMove returning -1 kept it looping forever.

12/3/26

write() works: trajectory commands from ros2_control move the real arm smoothly through my plugin (tested 12/1).

TODO: write these up
- Arm jumped to center on startup: on_configure set every state to 0, then on_activate copied state into command, so the first write() sent every joint to 0 rad. configure and activate run back to back at startup, so no read() happens in between. Fixed by deleting the zeroing loops and calling read() at the start of on_activate, so command = the real position.
- read() returned OK even when a servo failed (it used continue), so on_activate's safety check could copy a stale value. Changed it to return ERROR, so activation stops before anything moves.
- Why read before activating goes in on_activate, not on_configure: configure doesn't rerun when the arm is deactivated and reactivated, so a position read there could be stale.
- Jittery, slow motion: the trajectory controller sends a new goal every 10 ms, and each goal restarted the servo's acceleration ramp (ACC 50). Fixed with ACC 0 and a speed ceiling of 2000, letting the trajectory controller do the smoothing.
- Writing a goal position turns servo torque on automatically, so there's no explicit torque-on in on_activate (noted in a comment).
- A vector that's never sized (goal_position_ticks_) can't be indexed: writing [i] into an empty vector writes into memory it doesn't own. Sized it once in on_init.

12/3/26 (later)

Finished issue 4: wrote my first C++ gtest, added joint limit clamping in write(), and moved the port and baudrate into the xacro.

TODO: write these up
- First gtest: 5 tests for ticks_to_radians / radians_to_ticks. The test target is separate from the plugin, so it needed its own cxx_std_20 (std::numbers wasn't declared). One test failed because of the test itself: EXPECT_NEAR's tolerance was negative.
- colcon test output is mostly linters; running the test binary directly is much easier to read.
- Clamping: the limits live in info_.limits (a map from joint name to JointLimits), not inside info_.joints. Bugs on the way: storing radians in an s16, and clamping a value and then converting the unclamped one.
- A test command with 0.0 for every other joint swung the arm into the table. The arm rests folded, not centered; build test commands from the current /joint_states.
- "Nothing happened" debugging: the command was probably lost (ros2 topic pub --once can send before it connects; -w 1 waits). The launch log showed "Enforcing command limits is disabled", so my clamp is the only guard. A broken throttled log line segfaulted (it kept a reference to a temporary clock), but the stack trace proved the clamp branch was running.
- The resting elbow (~1.537) was past its 1.50 limit, so the clamp unfolded it every startup. Raised the limit to 1.55 (still inside the 1.577 stop).
- Port and baudrate come from <param> tags in the ros2_control xacro. info_ is empty until the base on_init runs, so read params after it. Stored the port as a std::string instead of a const char* pointing into someone else's string.

12/22/26

Milestone 2 (Gazebo twin) sim side done: `bringup.launch.py mode:=sim` starts Gazebo Harmonic, spawns the arm, and the same joint_trajectory_controller command moves it. Mock and real modes are unchanged. (Wired up with Claude's help so I can spend time on job-relevant work.)

TODO: write these up
- gazebo_ros is Gazebo Classic; Jazzy uses Gazebo Harmonic through ros_gz_sim (gz_sim.launch.py to start it, the create node to spawn from /robot_description).
- Meshes weren't found: Gazebo turns package:// into model:// and searches GZ_SIM_RESOURCE_PATH, so the launch file appends the parent of so101_description's share folder.
- In sim, gz_ros2_control/GazeboSimSystem replaces my C++ plugin, and Gazebo runs its own controller manager (loaded by a <gazebo> plugin pointed at controllers.yaml), so ros2_control_node only starts outside sim.
- The arm gets a fixed world -> base_link joint in sim only, so it can't tip over.
- Sim time: Gazebo's clock is bridged to /clock with ros_gz_bridge, and robot_state_publisher and RViz use use_sim_time in sim.

