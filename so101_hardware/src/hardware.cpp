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


  // ON_INIT FUNCTION
  // Checks if the hardware is configured correctly. 
  // Checks if the joint has the correct number of command and state interfaces.
  // Initializes the servo ids
  hardware_interface::CallbackReturn SO101Hardware::on_init(
  const hardware_interface::HardwareComponentInterfaceParams & params)
{
  // Init servo ids
  ids_ = {1, 2, 3, 4, 5, 6};
  position_ = 0;
  speed_ = 0;

  sm_st.syncReadRxBuff = nullptr;
  sm_st.syncReadRxBuffMax = sizeof(rx_packet_);
  
  if (
    hardware_interface::SystemInterface::on_init(params) !=
    hardware_interface::CallbackReturn::SUCCESS)
  {
    return hardware_interface::CallbackReturn::ERROR;
  }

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





// TODO: Implement the on_configure function
hardware_interface::CallbackReturn SO101Hardware::on_configure(
  const rclcpp_lifecycle::State & /*previous_state*/)
{

  // Initialize the servo communication
  if(!sm_st.begin(Baudrate, DeviceName)){
    RCLCPP_ERROR(get_logger(), "Failed to init sms/sts motor!");
    return hardware_interface::CallbackReturn::ERROR;
  }
  // Initialize the sync read buffers for the expected data size
	sm_st.syncReadBegin(ids_.size(), sizeof(rx_packet_));

  // reset values always when configuring hardware
  for (const auto & [name, descr] : joint_state_interfaces_)
  {
    set_state(name, 0.0);
  }
  for (const auto & [name, descr] : joint_command_interfaces_)
  {
    set_command(name, 0.0);
  }
  RCLCPP_INFO(get_logger(), "Successfully configured!");

  return hardware_interface::CallbackReturn::SUCCESS;
}





// TODO: Implement the on_activate function
hardware_interface::CallbackReturn SO101Hardware::on_activate(
  const rclcpp_lifecycle::State & /*previous_state*/)
{
  // command and state should be equal when starting
  for (const auto & [name, descr] : joint_state_interfaces_) {
    set_command(name, get_state(name));
  }

  RCLCPP_INFO(get_logger(), "Successfully activated!");

  return hardware_interface::CallbackReturn::SUCCESS;
}





// TODO: Implement the on_deactivate function
hardware_interface::CallbackReturn SO101Hardware::on_deactivate(
  const rclcpp_lifecycle::State & /*previous_state*/) {
  // // Wait until all servos are stopped
	// bool all_stopped = false;
	// while (!all_stopped){
	// 	all_stopped = true;
	// 	for (uint8_t i = 0; i < ids_.size(); i++){
	// 		if (sm_st.ReadMove(ids_[i]) != 0){
	// 			all_stopped = false;
	// 		}
	// 	}
	// 	usleep(10 * 1000);
	// }
	
	// Disable the torque
	for(uint8_t i = 0; i < ids_.size(); i++){
		sm_st.EnableTorque(ids_[i], 0);
	}
  return hardware_interface::CallbackReturn::SUCCESS;
}




// TODO: Implement the on_cleanup function
hardware_interface::CallbackReturn SO101Hardware::on_cleanup(
  const rclcpp_lifecycle::State & /*previous_state*/) {
  // End the sync read and close the port
  sm_st.syncReadEnd();
  sm_st.end();
  return hardware_interface::CallbackReturn::SUCCESS;
}





// TODO: Implement the read function
hardware_interface::return_type SO101Hardware::read(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & /*period*/) {
	// Send a synchronous read command to all servos
		sm_st.syncReadPacketTx(ids_.data(), ids_.size(), SMS_STS_PRESENT_POSITION_L, sizeof(rx_packet_));
    		
    for(uint8_t i=0; i < ids_.size(); i++) {
      //Receive ID[i] synchronous read return packet
      if(!sm_st.syncReadPacketRx(ids_[i], rx_packet_)){
        RCLCPP_ERROR(get_logger(), "ID:%d sync read error!", ids_[i]);
        continue;//Reception decoding failed
      }
      position_ = sm_st.syncReadRxPacketToWrod(15); //Decode two bytes, bit15 is direction bit, parameter=0 means no direction bit
      speed_ = sm_st.syncReadRxPacketToWrod(15);  //Decode two bytes, bit15 is direction bit, parameter=0 means no direction bit

      // Set the state of the joint
      set_state(info_.joints[i].name + "/position", ticks_to_radians(position_));	
    }
  return hardware_interface::return_type::OK;
}





// TODO: Implement the write function
hardware_interface::return_type SO101Hardware::write(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & /*period*/)
{
  return hardware_interface::return_type::OK;
}
}  // namespace so101_hardware




#include "pluginlib/class_list_macros.hpp"

PLUGINLIB_EXPORT_CLASS(
  so101_hardware::SO101Hardware, hardware_interface::SystemInterface)