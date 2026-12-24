/* Helps prevent header files from being included multiple times*/
#pragma once

namespace vex {
class competition;
}

/* These prevent header files from being included multiple times*/


// Distance drives hold the starting IMU heading; return false on invalid input,
// unavailable feedback, or driver-control cancellation/timeout.
// Positive distance is forward; encoder readings are preserved for odometry.
// Optional driverControl enables stick/mode cancellation and a 5-second timeout.
bool drivePID(double targetInches, double kP = 6, double kI = 0.15, double kD = 0.05,
              vex::competition* driverControl = nullptr);
// Relative turn in degrees: positive clockwise, negative counterclockwise.
void turnPID(double targetAngle, double kP = 0.5, double kI = 0.005, double kD = 0.04);
bool testPid(double targetInches, double timeSlice, double tolerance);
// Relative turn in degrees: positive clockwise, negative counterclockwise.
void testTurnPid(double targetAngle, double timeSlice = 0.02, double tolerance = 2.0);
void displayTestPidGains();
double getCurrentPosition();
void updateMotorDisplay();
