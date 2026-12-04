cmake_minimum_required(VERSION 3.8)
project(so101_hardware)

# Build the vendored Feetech SDK (defines the static library target "SCServo").
# Added before the warning flags below so its code isn't compiled with them.
add_subdirectory(third_party/SCServo_Linux)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(hardware_interface REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_lifecycle REQUIRED)

# ---------------------------------------------------------------------------
# The ros2_control plugin: a SHARED library (.so) that ros2_control_node loads at runtime
# ---------------------------------------------------------------------------
add_library(so101_hardware SHARED src/hardware.cpp src/conversions.cpp)
target_compile_features(so101_hardware PUBLIC cxx_std_20)

# Where to find "so101_hardware/hardware.hpp": the source folder while building,
# the installed folder afterwards.
target_include_directories(so101_hardware PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include/${PROJECT_NAME}>
)

target_link_libraries(so101_hardware PUBLIC
  hardware_interface::hardware_interface
  pluginlib::pluginlib
  rclcpp::rclcpp
  rclcpp_lifecycle::rclcpp_lifecycle
  SCServo   # the header includes scservo/SCServo.h, so the SDK is part of the plugin
)

# Register this package's plugins (described in so101_hardware.xml) with pluginlib,
# under the hardware_interface base package, so ros2_control can find them by name.
pluginlib_export_plugin_description_file(hardware_interface so101_hardware.xml)

# ---------------------------------------------------------------------------
# Standalone serial test programs (no ROS)
# ---------------------------------------------------------------------------
add_executable(read_positions src/test_sdk_read.cpp)
target_link_libraries(read_positions PRIVATE SCServo)

add_executable(write_positions src/test_sdk_write.cpp)
target_link_libraries(write_positions PRIVATE SCServo)

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
install(TARGETS so101_hardware
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(DIRECTORY include/ DESTINATION include/${PROJECT_NAME})

# lets `ros2 run so101_hardware read_positions` / `write_positions` find them
install(TARGETS read_positions write_positions
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_conversions test/conversion_tests.cpp src/conversions.cpp)
  target_include_directories(test_conversions PRIVATE include)
  target_compile_features(test_conversions PRIVATE cxx_std_20)
endif()

ament_package()
