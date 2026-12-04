#include "so101_hardware/hardware.hpp"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream> 
#include <string>
#include <vector>

#include "hardware_interface/types/hardware_interface_type_values.hpp"
#include "rclcpp/rclcpp.hpp"

#include "so101_hardware/conversions.hpp"

namespace so101_hardware
{
  // ON INIT CALLBACK FUNCTION
  hardware_interface::CallbackReturn SO101Hardware::on_init(
  const hardware_interface::HardwareComponentInterfaceParams & params) {
  // Init servo ids, current position, current speed
  ids_ = {1, 2, 3, 4, 5, 6};
  position_ = 0;
  speed_ = 0;

  // Init goal speeds for each servo, and acceleration per servo
  goal_position_ticks_.resize(ids_.size());
  goal_speeds_ = {2000, 2000, 2000, 2000, 2000, 2000};
  goal_accs_ = {0, 0, 0, 0, 0, 0};

  sm_st.syncReadRxBuff = nullptr;
  sm_st.syncReadRxBuffMax = 0;
  
  if (
    hardware_interface::SystemInterface::on_init(params) !=
    hardware_interface::CallbackReturn::SUCCESS)
  {
    return hardware_interface::CallbackReturn::ERROR;
  }

  Baudrate = std::stoi(info_.hardware_parameters.at("baudrate"));
  DeviceName = info_.hardware_parameters.at("port");

  for (const hardware_interface::ComponentInfo & joint : info_.joints)
  {
    // SO101Hardware has exactly one state and command interface on each joint
    if (joint.command_interfaces.size() != 1)
    {
      RCLCPP_FATAL(
        get_logger(), "Joint '%s' has %zu command interfaces found. 1 expected.",
        joint.name.c_str(), joint.command_interfaces.size());
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.command_interfaces[0].name != hardware_interface::HW_IF_POSITION)
    {
      RCLCPP_FATAL(
        get_logger(), "Joint '%s' have %s command interfaces found. '%s' expected.",
        joint.name.c_str(), joint.command_interfaces[0].name.c_str(),
        hardware_interface::HW_IF_POSITION);
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.state_interfaces.size() != 1)
    {
      RCLCPP_FATAL(
        get_logger(), "Joint '%s' has %zu state interface. 1 expected.", joint.name.c_str(),
        joint.state_interfaces.size());
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.state_interfaces[0].name != hardware_interface::HW_IF_POSITION)
    {
      RCLCPP_FATAL(
        get_logger(), "Joint '%s' have %s state interface. '%s' expected.", joint.name.c_str(),
        joint.state_interfaces[0].name.c_str(), hardware_interface::HW_IF_POSITION);
      return hardware_interface::CallbackReturn::ERROR;
    }
  }

  return hardware_interface::CallbackReturn::SUCCESS;
}





// ON CONFIGURE CALLBACK FUNCTION
hardware_interface::CallbackReturn SO101Hardware::on_configure(
  const rclcpp_lifecycle::State & /*previous_state*/) {
  // Initialize the servo communication
  if(!sm_st.begin(Baudrate, DeviceName.c_str())){
    RCLCPP_ERROR(get_logger(), "Failed to init sms/sts motor!");
    return hardware_interface::CallbackReturn::ERROR;
  }
  // Initialize the sync read buffers for the expected data size
	sm_st.syncReadBegin(ids_.size(), sizeof(rx_packet_));

  RCLCPP_INFO(get_logger(), "Successfully configured!");

  return hardware_interface::CallbackReturn::SUCCESS;
}




// ON ACTIVATE CALLBACK FUNCTION
hardware_interface::CallbackReturn SO101Hardware::on_activate(
  const rclcpp_lifecycle::State & /*previous_state*/) {
  
    // NOTE: Torque is automatically enabled when the servo 
    // receives a command.
  
    // 1. Fill the STATE boxes with the real servo positions
  if (read(rclcpp::Time(0), rclcpp::Duration(0, 0)) != hardware_interface::return_type::OK) {
    RCLCPP_ERROR(get_logger(), "Could not read servo positions before activating");
    return hardware_interface::CallbackReturn::ERROR;
  }
  
    // command and state should be equal when starting
  for (const auto & [name, descr] : joint_state_interfaces_) {
    set_command(name, get_state(name));
  }

  for (const auto & joint : info_.joints) {
  const auto & lim = info_.limits.at(joint.name);
  RCLCPP_INFO(rclcpp::get_logger("SO101Hardware"), "%s: has_limits=%d min=%f max=%f",
    joint.name.c_str(), lim.has_position_limits, lim.min_position, lim.max_position);
}

  RCLCPP_INFO(get_logger(), "Successfully activated!");

  return hardware_interface::CallbackReturn::SUCCESS;
}




// ON DEACTIVATE CALLBACK FUNCTION
// TODO: Implement the wait until all servos are stopped
hardware_interface::CallbackReturn SO101Hardware::on_deactivate(
  const rclcpp_lifecycle::State & /*previous_state*/) {
	// Disable the torque
	for(uint8_t i = 0; i < ids_.size(); i++){
		sm_st.EnableTorque(ids_[i], 0);
	}
  return hardware_interface::CallbackReturn::SUCCESS;
}




// ON CLEANUP CALLBACK FUNCTION
hardware_interface::CallbackReturn SO101Hardware::on_cleanup(
  const rclcpp_lifecycle::State & /*previous_state*/) {
  // End the sync read and close the port
  sm_st.syncReadEnd();
  sm_st.end();
  return hardware_interface::CallbackReturn::SUCCESS;
}





// READ CALLBACK FUNCTION
hardware_interface::return_type SO101Hardware::read(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & /*period*/) {
	// Send a synchronous read command to all servos
		sm_st.syncReadPacketTx(ids_.data(), ids_.size(), SMS_STS_PRESENT_POSITION_L, sizeof(rx_packet_));
    		
    for(uint8_t i=0; i < ids_.size(); i++) {
      //Receive ID[i] synchronous read return packet
      if(!sm_st.syncReadPacketRx(ids_[i], rx_packet_)){
        RCLCPP_ERROR(get_logger(), "ID:%d sync read error!", ids_[i]);
        return hardware_interface::return_type::ERROR;//Reception decoding failed
      }
      position_ = sm_st.syncReadRxPacketToWrod(15); //Decode two bytes, bit15 is direction bit, parameter=0 means no direction bit
      speed_ = sm_st.syncReadRxPacketToWrod(15);  //Decode two bytes, bit15 is direction bit, parameter=0 means no direction bit

      // Set the state of the joint
      set_state(info_.joints[i].name + "/position", ticks_to_radians(position_));	
    }
  return hardware_interface::return_type::OK;
}





// WRITE CALLBACK FUNCTION
hardware_interface::return_type SO101Hardware::write(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & /*period*/) {
    for (uint8_t i = 0; i < ids_.size(); i++) {
    double position_radians = get_command(info_.joints[i].name + "/position");
    
    // Clamp the position to the limits
    if (position_radians > info_.limits.at(info_.joints[i].name).max_position) {
      position_radians = info_.limits.at(info_.joints[i].name).max_position;
    }
    if (position_radians < info_.limits.at(info_.joints[i].name).min_position) {
      position_radians = info_.limits.at(info_.joints[i].name).min_position;
    }

    // Convert the command to ticks
    goal_position_ticks_[i] = radians_to_ticks(position_radians);
  }
  // Send the command to the servos
  sm_st.SyncWritePosEx(ids_.data(), ids_.size(), goal_position_ticks_.data(), goal_speeds_.data(), goal_accs_.data());
  return hardware_interface::return_type::OK;
}
}  // namespace so101_hardware




#include "pluginlib/class_list_macros.hpp"

PLUGINLIB_EXPORT_CLASS(
  so101_hardware::SO101Hardware, hardware_interface::SystemInterface)