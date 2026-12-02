#ifndef SO101_HARDWARE_HPP_
#define SO101_HARDWARE_HPP_

#include <memory>
#include <string>
#include <vector>

#include "hardware_interface/handle.hpp"
#include "hardware_interface/hardware_info.hpp"
#include "hardware_interface/system_interface.hpp"
#include "hardware_interface/types/hardware_interface_return_values.hpp"
#include "rclcpp/macros.hpp"
#include "rclcpp_lifecycle/node_interfaces/lifecycle_node_interface.hpp"
#include "rclcpp_lifecycle/state.hpp"

// SDK includes
#include <iostream>
#include <cstdint>
#include <scservo/SCServo.h>

namespace so101_hardware
{
class SO101Hardware : public hardware_interface::SystemInterface
{
public:
  RCLCPP_SHARED_PTR_DEFINITIONS(SO101Hardware)

  hardware_interface::CallbackReturn on_init(
    const hardware_interface::HardwareComponentInterfaceParams & params) override;

  hardware_interface::CallbackReturn on_configure(
    const rclcpp_lifecycle::State & previous_state) override;

  hardware_interface::CallbackReturn on_activate(
    const rclcpp_lifecycle::State & previous_state) override;

  hardware_interface::CallbackReturn on_deactivate(
    const rclcpp_lifecycle::State & previous_state) override;

  hardware_interface::CallbackReturn on_cleanup(
    const rclcpp_lifecycle::State & previous_state) override;

  hardware_interface::return_type read(
    const rclcpp::Time & time, const rclcpp::Duration & period) override;

  hardware_interface::return_type write(
    const rclcpp::Time & time, const rclcpp::Duration & period) override;

// Private variables
private:
  // SMS/STS object
  SMS_STS sm_st;
  
  // Configuration:
  // Servo IDs, baudrate, and device name for the serial port
  std::vector<uint8_t> ids_;
  uint8_t rx_packet_[4];
  int Baudrate = 1000000;
  const char* DeviceName = "/dev/ttyACM0";
  
  // Read variables:
  // Current position and speed for each joint
  int16_t position_;
  int16_t speed_;

  // Write variables:
  // Goal position, speed, and acceleration for each joint
  std::vector<s16> goal_position_ticks_;
  std::vector<u16> goal_speeds_;
  std::vector<u8> goal_accs_;

};

}  // namespace so101_hardware

#endif  // SO101_HARDWARE_HPP_