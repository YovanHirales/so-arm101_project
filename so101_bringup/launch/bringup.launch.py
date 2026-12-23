"""Bring up the SO-101 with ros2_control: controllers, hardware, and RViz.

Usage:
  ros2 launch so101_bringup bringup.launch.py              # mock hardware (default)
  ros2 launch so101_bringup bringup.launch.py mode:=real   # real arm, through the C++ plugin
  ros2 launch so101_bringup bringup.launch.py mode:=sim    # the arm in Gazebo Harmonic
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, AppendEnvironmentVariable
from launch.substitutions import (
    Command, EqualsSubstitution, LaunchConfiguration, PathJoinSubstitution)
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.conditions import IfCondition, UnlessCondition


def generate_launch_description():
    # Two packages now: the model lives in so101_description, the controller config here.
    description_share = FindPackageShare('so101_description')
    bringup_share = FindPackageShare('so101_bringup')

    model_arg = DeclareLaunchArgument(
        'model',
        default_value=PathJoinSubstitution([description_share, 'urdf', 'so101_model.urdf.xacro']),
        description='Absolute path to the robot xacro file',
    )
    rviz_config_arg = DeclareLaunchArgument(
        'rviz_config',
        default_value=PathJoinSubstitution([description_share, 'rviz', 'display.rviz']),
        description='Absolute path to the RViz config file',
    )
    mode_arg = DeclareLaunchArgument(
        'mode',
        default_value='mock',
        choices=['mock', 'real', 'sim'],
        description='Hardware to use: mock (fake, echoes commands), real (the arm), or sim (Gazebo)',
    )
    port_arg = DeclareLaunchArgument(
        'port',
        default_value='/dev/ttyACM0',
        description='Serial port of the servo bus (used only when mode:=real)',
    )

    gz_args_arg = DeclareLaunchArgument(
        'gz_args',
        default_value='-r empty.sdf',
        description='Arguments for gz sim (used only when mode:=sim). -r starts it running; '
                    'add -s for a headless server with no Gazebo window',
    )
    rviz_arg = DeclareLaunchArgument(
        'rviz', default_value='true', description='Start RViz')

    # True when mode:=sim. Gazebo nodes start only in sim, ros2_control_node only outside it,
    # and in sim every node uses Gazebo's clock (/clock) instead of the wall clock.
    is_sim = EqualsSubstitution(LaunchConfiguration('mode'), 'sim')
    use_sim_time = ParameterValue(is_sim, value_type=bool)

    # Runs: xacro <model> mode:=<mode> port:=<port>
    # The list items are joined into one command, so the spaces inside the strings matter.
    # mode picks the <plugin> inside the <ros2_control> block (see so101.ros2_control.xacro);
    # port fills its <param name="port">, which the C++ plugin reads in on_init.
    robot_description = ParameterValue(
        Command(['xacro ', LaunchConfiguration('model'), ' mode:=', LaunchConfiguration('mode'),
                 ' port:=', LaunchConfiguration('port')]),
        value_type=str,
    )

    # Publishes TF from /joint_states, and republishes the URDF on the /robot_description topic.
    # The controller manager reads the URDF (including the <ros2_control> block) from that topic.
    robot_state_publisher = Node(
        package='robot_state_publisher',
        executable='robot_state_publisher',
        parameters=[{'robot_description': robot_description, 'use_sim_time': use_sim_time}],
        output='screen',
    )

    # The controller manager: loads the hardware plugin named in the URDF, then runs the
    # read -> update controllers -> write loop at update_rate from controllers.yaml.
    # Not in sim: there, Gazebo's gz_ros2_control plugin runs its own controller manager.
    controller_manager = Node(
        package='controller_manager',
        executable='ros2_control_node',
        parameters=[PathJoinSubstitution([bringup_share, 'config', 'controllers.yaml'])],
        output='screen',
        condition=UnlessCondition(is_sim),
    )

    # Spawners ask the controller manager to load, configure, and activate one controller each.
    # They wait for the controller manager to come up, then exit once their controller is active.
    joint_state_broadcaster_spawner = Node(
        package='controller_manager',
        executable='spawner',
        arguments=['joint_state_broadcaster', '--controller-manager-timeout', '60'],
        output='screen',
    )
    joint_trajectory_controller_spawner = Node(
        package='controller_manager',
        executable='spawner',
        arguments=['joint_trajectory_controller', '--controller-manager-timeout', '60'],
        output='screen',
    )

    rviz = Node(
        package='rviz2',
        executable='rviz2',
        arguments=['-d', LaunchConfiguration('rviz_config')],
        parameters=[{'use_sim_time': use_sim_time}],
        output='screen',
        condition=IfCondition(LaunchConfiguration('rviz')),
    )

    # ---- Gazebo (mode:=sim only) ----
    # Gazebo turns package://so101_description/... mesh paths into model://so101_description/...
    # and looks for that folder in GZ_SIM_RESOURCE_PATH, so add the parent of our share folder.
    gz_resource_path = AppendEnvironmentVariable(
        'GZ_SIM_RESOURCE_PATH',
        PathJoinSubstitution([description_share, '..'])
    )

    gazebo_launch = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([FindPackageShare('ros_gz_sim'), 'launch', 'gz_sim.launch.py']),
        ),
        launch_arguments={'gz_args': LaunchConfiguration('gz_args')}.items(),
        condition=IfCondition(is_sim),
    )

    robot_spawn_node = Node(
        package='ros_gz_sim',
        executable='create',
        arguments=['-topic', 'robot_description', '-name', 'so101'],
        output='screen',
        condition=IfCondition(is_sim),
    )

    # Gazebo's clock -> ROS /clock, so use_sim_time nodes follow simulation time.
    clock_bridge = Node(
        package='ros_gz_bridge',
        executable='parameter_bridge',
        arguments=['/clock@rosgraph_msgs/msg/Clock[gz.msgs.Clock'],
        output='screen',
        condition=IfCondition(is_sim),
    )

    return LaunchDescription([
        model_arg,
        rviz_config_arg,
        mode_arg,
        port_arg,
        gz_args_arg,
        rviz_arg,
        gz_resource_path,  # before Gazebo starts
        gazebo_launch,  # sim only
        clock_bridge,  # sim only
        robot_state_publisher,  # publishes TF and the URDF on /robot_description
        robot_spawn_node,  # sim only: spawns the URDF from /robot_description into Gazebo
        controller_manager,  # ros2_control engine (mock/real only)
        joint_state_broadcaster_spawner,  # publishes /joint_states
        joint_trajectory_controller_spawner,  # moves the arm
        rviz,
    ])
