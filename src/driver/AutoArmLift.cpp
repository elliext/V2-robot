#include "vex.h"
#include "AutoArmLift.h"
#include <cmath>

using namespace vex;
extern vex::competition Competition;

namespace {
// Set these three values after measuring the arm's lowered position and lift.
constexpr bool kAutoArmLiftEnabled = false;
constexpr double kLoweredArmPositionDegrees = 0;
constexpr double kLiftDegrees = 0;

constexpr double kLoweredToleranceDegrees = 10;
constexpr double kRecentClawMs = 6000;
constexpr double kMotionThresholdRpm = 5;
constexpr double kLiftSpeedPercent = 25;
constexpr double kLiftTimeoutMs = 1500;

bool lifting = false;
bool usedThisReverse = false;
bool sawClawClosing = false;
bool faultReported = false;
timer sinceClawClosing;
timer liftTimer;

bool manualArmRequested() {
  return Controller.ButtonL1.pressing() || Controller.ButtonL2.pressing() ||
      Controller.ButtonB.pressing();
}

bool stopLift() {
  if (!lifting) return false;
  Arm.stop(hold);
  lifting = false;
  return true;
}

bool fault(const char* reason) {
  Arm.stop(hold);
  lifting = false;
  if (!faultReported) {
    printf("Auto arm lift: %s\n", reason);
    Controller.Screen.clearLine(2);
    Controller.Screen.setCursor(2, 1);
    Controller.Screen.print("Auto lift: stopped");
    Controller.rumble("---");
    faultReported = true;
  }
  return !manualArmRequested();
}
}

bool autoArmLift(bool resetState) {
  if (resetState) {
    stopLift();
    usedThisReverse = false;
    sawClawClosing = false;
    faultReported = false;
  }
  if (!kAutoArmLiftEnabled || !Competition.isEnabled() ||
      !Competition.isDriverControl()) {
    const bool stopped = stopLift();
    sawClawClosing = false;
    usedThisReverse = false;
    return stopped;
  }
  if (!std::isfinite(kLoweredArmPositionDegrees) ||
      !std::isfinite(kLiftDegrees) || kLiftDegrees <= 0) {
    return fault("configure a finite lowered position and positive lift amount.");
  }

  if (!claw.installed()) return fault("claw motor unavailable.");
  const double clawSpeed = claw.velocity(rpm);
  if (!std::isfinite(clawSpeed)) return fault("invalid claw velocity.");
  if (clawSpeed > kMotionThresholdRpm) {
    sawClawClosing = true;
    sinceClawClosing.reset();
  }

  // Manual arm commands always take over, including the L1+L2 drive shortcut.
  if (manualArmRequested()) {
    lifting = false;
    return false;
  }

  if (!ArmLeft.installed() || !ArmRight.installed()) {
    return fault("arm motor unavailable.");
  }
  const double leftPosition = ArmLeft.position(degrees);
  const double rightPosition = ArmRight.position(degrees);
  if (!std::isfinite(leftPosition) || !std::isfinite(rightPosition)) {
    return fault("invalid arm position.");
  }

  motor* driveMotors[] = {&LeftFront, &LeftBack, &RightFront, &RightBack};
  bool backingUp = Controller.Axis3.position() < -5;
  for (motor* device : driveMotors) {
    if (!device->installed()) return fault("drive motor unavailable.");
    const double speed = device->velocity(rpm);
    if (!std::isfinite(speed)) return fault("invalid drive velocity.");
    // Robot forward uses negative motor rotation on this drivetrain.
    backingUp = backingUp && speed > kMotionThresholdRpm;
  }
  faultReported = false;

  if (!backingUp) {
    usedThisReverse = false;
    return stopLift();
  }
  const bool recentClosing = sawClawClosing &&
      sinceClawClosing.time(msec) < kRecentClawMs;
  if (!recentClosing) return stopLift();

  if (lifting) {
    if (ArmLeft.isDone() && ArmRight.isDone()) return stopLift();
    if (liftTimer.time(msec) >= kLiftTimeoutMs) {
      return fault("lift timed out.");
    }
    return true;
  }

  const bool lowered =
      std::fabs(leftPosition - kLoweredArmPositionDegrees) <= kLoweredToleranceDegrees &&
      std::fabs(rightPosition - kLoweredArmPositionDegrees) <= kLoweredToleranceDegrees;
  if (usedThisReverse || !lowered) return false;

  usedThisReverse = true;
  lifting = true;
  liftTimer.reset();
  Arm.spinFor(reverse, kLiftDegrees, degrees, kLiftSpeedPercent,
              velocityUnits::pct, false);
  return true;
}
