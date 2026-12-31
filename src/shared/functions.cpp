#include "vex.h"
#include "functions.h"
#include <cmath>

using namespace vex;

namespace {
double positionOffsetInches = 0;
vex::mutex positionOffsetMutex;
}

double readPositionOffset() {
  positionOffsetMutex.lock();
  const double offset = positionOffsetInches;
  positionOffsetMutex.unlock();
  return offset;
}

double degreesToInches(double motorDegrees) {
  const double wheelCircumference = 3.25 * M_PI;
  const double gearRatio = 5.0 / 3.0;
  // Forward travel uses reverse motor rotation on this drivetrain.
  return -motorDegrees / 360.0 * wheelCircumference / gearRatio;
}

double getCurrentPosition() {
  double leftAvg = (LeftFront.position(degrees) + LeftBack.position(degrees)) / 2.0;
  double rightAvg = (RightFront.position(degrees) + RightBack.position(degrees)) / 2.0;
  return degreesToInches((leftAvg + rightAvg) / 2.0) - readPositionOffset();
}

void resetPidPosition() {
  // Keep the motor encoders unchanged so odometry remains continuous.
  const double position = getCurrentPosition();
  positionOffsetMutex.lock();
  positionOffsetInches += position;
  positionOffsetMutex.unlock();
}
