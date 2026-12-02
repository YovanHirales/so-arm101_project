#include "so101_hardware/conversions.hpp"
#include <cmath>
#include <numbers>

namespace so101_hardware
{
// STS3215 Servo Parameters
const double TICKS_PER_REV = 4096.0;
const int CENTER_TICK = 2047;

double ticks_to_radians(int ticks)
{
    return ((ticks - CENTER_TICK) / TICKS_PER_REV) * (std::numbers::pi * 2);
}

int radians_to_ticks(double radians)
{
  return std::round(CENTER_TICK + radians * (TICKS_PER_REV / (std::numbers::pi * 2)));
}
}