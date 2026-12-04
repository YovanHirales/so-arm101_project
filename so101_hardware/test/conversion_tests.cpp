#include <gtest/gtest.h>
#include <numbers>
#include "so101_hardware/conversions.hpp"

using so101_hardware::ticks_to_radians;
using so101_hardware::radians_to_ticks;

// TEST(GroupName, TestName) — one check per idea
TEST(Conversions, CenterTickIsZeroRadians)
{
  EXPECT_DOUBLE_EQ(ticks_to_radians(2047), 0.0);
}

TEST(Conversions, ZeroRadiansIsCenterTick)
{
  EXPECT_DOUBLE_EQ(radians_to_ticks(0.0), 2047);
}

TEST(Conversions, QuarterTurnIsPiOverTwoRadians)
{
  EXPECT_NEAR(ticks_to_radians(1023), -std::numbers::pi / 2, 0.002);
}

TEST(Conversions, QuarterTurnOppositeIsPiOverTwoRadians)
{
  EXPECT_NEAR(ticks_to_radians(3071), std::numbers::pi / 2, 0.002);
}

TEST(Conversions, RoundTrip)
{
  for (int t : {0, 1000, 2047, 3000, 4095}) {
    EXPECT_EQ(radians_to_ticks(ticks_to_radians(t)), t);
  }
}