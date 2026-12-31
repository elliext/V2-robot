/* Helps prevent header files from being included multiple times*/
#pragma once
#include "functions.h"

namespace vex {
class competition;
}

/* These prevent header files from being included multiple times*/


// Distance drives hold the starting IMU heading; return false on invalid input,
// unavailable feedback, timeout, or driver-control cancellation.
// Positive distance is forward; encoder readings are preserved for odometry.
// timeoutMs is milliseconds (defaults to 5 seconds).
// Optional driverControl enables stick/mode cancellation.
bool drivePID(double targetInches, double kP = 6, double kI = 0.15, double kD = 0.05,
              double timeoutMs = 5000,
              vex::competition* driverControl = nullptr);
// Relative turn in degrees: positive clockwise, negative counterclockwise.
void turnPID(double targetAngle, double kP = 0.5, double kI = 0.005, double kD = 0.04);
// Shared by testPid and straight autonomous moves; tune these in PID.cpp.
extern const double testPidKP;
extern const double testPidKI;
extern const double testPidKD;
// timeSlice is seconds; timeoutMs is milliseconds (defaults to 5 seconds).
// Timeout brakes the drivetrain and returns false; success still coasts.
bool testPid(double targetInches, double timeSlice, double tolerance,
             double timeoutMs = 5000);
// Relative turn in degrees: positive clockwise, negative counterclockwise.
void testTurnPid(double targetAngle, double timeSlice = 0.02, double tolerance = 2.0);
void displayTestPidGains();
void updateMotorDisplay();
