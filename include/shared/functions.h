#pragma once

// Converts motor degrees to forward-positive travel using the drivetrain gearing.
double degreesToInches(double motorDegrees);
// Average drivetrain travel in inches relative to the latest PID position reset.
double getCurrentPosition();
// Software offset helpers preserve hardware encoder readings for odometry.
double readPositionOffset();
void resetPidPosition();
