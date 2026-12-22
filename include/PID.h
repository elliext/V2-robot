#pragma once

#include <vex.h>
#include "robot-config.h"

// Drive target and tolerance are in inches; distance averages both back encoders.
// Optional driverControl enables stick/mode cancellation and a 5-second timeout.
void drivePID (double target, double maxIntegral = 500, double tolerance = 0.5,
               vex::competition* driverControl = nullptr);
// Integral is capped at +/-maxIntegral; timeoutMs is nonnegative, with 0 disabling timeout.
// Positive targets turn clockwise; negative targets turn counterclockwise.
// Success requires 150 ms inside tolerance at <=5 degrees/second.
void turnPID(double target, double maxIntegral= 500, double tolerance = 0.5,
             double timeoutMs = 0);
// Relative motor degrees, averaged from both arm encoders; positive moves forward.
void armPID(double target, double maxIntegral = 500, double tolerance = 0.5);
