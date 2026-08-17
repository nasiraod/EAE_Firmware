#include <gtest/gtest.h>

#include "pid.h"

// Proportional only step response Test
TEST(PIDController, ProportionalOnlyStepResponse) {
    PIDController pid{};
    PIDController_Init(&pid);
    pid.Kp = 2.0f;
    pid.limMin = -100.0f;
    pid.limMax = 100.0f;
    pid.T = 0.01f;

    float out = PIDController_Update(&pid, 5.0f, 0.0f);
    EXPECT_FLOAT_EQ(out, 10.0f);
}

// Zero Gain test
TEST(PIDController, ZeroGainTest) {
    PIDController pid{};
    pid.Kd = 0;
    pid.Ki = 0;
    pid.Kp = 0;

    pid.limMin = -100.0f;
    pid.limMax = 100.0f;
    pid.T = 0.01f;
    PIDController_Init(&pid);

    float out = PIDController_Update(&pid, 5.0f, 0.0f);
    EXPECT_FLOAT_EQ(out, 0.0f);

}