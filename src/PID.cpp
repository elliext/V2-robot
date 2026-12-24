#include "vex.h"
#include "PID.h"
#include <cmath>

using namespace vex;

namespace {
double positionOffsetInches = 0;
vex::mutex positionOffsetMutex;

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

void stopDT() {
  Drive.stop(brake);
}

void spinLeftDT(double power) {
  LeftDrive.spin(reverse, power, percent);
}

void spinRightDT(double power) {
  RightDrive.spin(reverse, power, percent);
}

void resetPidPosition() {
  // Keep the motor encoders unchanged so odometry remains continuous.
  const double position = getCurrentPosition();
  positionOffsetMutex.lock();
  positionOffsetInches += position;
  positionOffsetMutex.unlock();
}

bool readPidPosition(double &position) {
  position = getCurrentPosition();
  if (LeftFront.installed() && LeftBack.installed() &&
      RightFront.installed() && RightBack.installed() &&
      std::isfinite(position)) {
    return true;
  }
  stopDT();
  printf("Drive PID: drivetrain encoder feedback unavailable or invalid.\n");
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Drive: encoder fault");
  return false;
}

bool readPidHeading(double &heading) {
  heading = inertialSensor.rotation(degrees);
  if (inertialSensor.installed() && !inertialSensor.isCalibrating() &&
      std::isfinite(heading)) {
    return true;
  }

  stopDT();
  printf("PID: inertial sensor unavailable, calibrating, or invalid.\n");
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Drive: IMU not ready");
  return false;
}

bool spinPidWithHeading(double power, double targetHeading) {
  double currentHeading;
  if (!readPidHeading(currentHeading)) return false;

  const double headingKP = 1.0;
  double correction = headingKP *
      std::remainder(currentHeading - targetHeading, 360.0);
  correction = std::fmax(-fabs(power), std::fmin(fabs(power), correction));
  double leftPower = power - correction;
  double rightPower = power + correction;
  double maxPower = std::fmax(fabs(leftPower), fabs(rightPower));
  if (maxPower > 100) {
    leftPower *= 100.0 / maxPower;
    rightPower *= 100.0 / maxPower;
  }
  spinLeftDT(leftPower);
  spinRightDT(rightPower);
  return true;
}
}

//PID function for forwards/backwards motion
bool drivePID(double targetInches, double kP, double kI, double kD,
              vex::competition* driverControl) {
  if (!std::isfinite(targetInches) || !std::isfinite(kP) ||
      !std::isfinite(kI) || !std::isfinite(kD)) {
    stopDT();
    printf("Drive PID: target and gains must be finite.\n");
    Controller.rumble("---");
    return false;
  }
  double targetHeading;
  if (!readPidHeading(targetHeading)) return false;
  double position;
  if (!readPidPosition(position)) return false;

  resetPidPosition();
  vex::timer driveTimer;

  double error = targetInches;
  double integral = 0;
  double derivative = 0;

  double lastError = 0;
  double maxIntegral = 100;
  const double toleranceInches = 0.1;
  int displayCounter = 0;

  if (!driverControl) {
    Controller.Screen.clearLine(1);
    Controller.Screen.setCursor(1, 1);
    Controller.Screen.print("Drive P:%.6g", kP);
  }

  while (fabs(error) > toleranceInches) {
    if (driverControl &&
        (!driverControl->isEnabled() || !driverControl->isDriverControl() ||
         abs(Controller.Axis3.position()) >= 10 ||
         abs(Controller.Axis1.position()) >= 10)) {
      stopDT();
      printf("Driver PID move: cancelled by sticks or competition mode change.\n");
      return false;
    }
    if (driverControl && driveTimer.time(msec) >= 5000) {
      stopDT();
      printf("Driver PID move: timed out after 5 seconds.\n");
      Controller.rumble("---");
      return false;
    }
    if (!readPidPosition(position)) return false;
    error = targetInches - position;
    if (fabs(error) <= toleranceInches) break;

    integral += error * 0.020; //add to the integral sum to sum up error over time

    // Anti-windup
    if (integral > maxIntegral) integral = maxIntegral;
    if (integral < -1 * maxIntegral) integral = -1 * maxIntegral;

    derivative = (error - lastError) / 0.020; //find the rate of change of the error over time
    lastError = error;

    double power = (kP * error) + (kI * integral) + (kD * derivative);

    // Clamp output
    if (power > 100) power = 100;
    if (power < -100) power = -100;

    power *= 0.5;

    if (!driverControl && displayCounter++ % 5 == 0) {
      Controller.Screen.clearLine(2);
      Controller.Screen.setCursor(2, 1);
      Controller.Screen.print("Output:%.6g%%", power);
    }

    if (!spinPidWithHeading(power, targetHeading)) return false;

    task::sleep(20); // small loop delay
  }

  Drive.stop(hold);
  if (!driverControl) {
    Controller.Screen.clearLine(2);
    Controller.Screen.setCursor(2, 1);
    Controller.Screen.print("Drive done");
  }
  return true;

}

//PID function for rotating clockwise (CW) or counterclockwise (CCW)
void turnPID(double targetAngle, double kP, double kI, double kD) {
  if (!std::isfinite(targetAngle) || !std::isfinite(kP) ||
      !std::isfinite(kI) || !std::isfinite(kD)) {
    stopDT();
    printf("Turn PID: target and gains must be finite.\n");
    Controller.rumble("---");
    return;
  }
  double heading;
  if (!readPidHeading(heading)) return;

  // Reset inertial rotation value
  inertialSensor.setRotation(0, degrees);

  // PID state
  double error = targetAngle;
  double integral = 0;
  double derivative = 0;
  double lastError = 0;
  const double maxIntegral = 100;

  // loop til we’re close
  while (fabs(error) > 2.0) {

    if (!readPidHeading(heading)) return;
    error = targetAngle - heading;
    if (fabs(error) <= 2.0) break;
    integral += error * 0.020;

    if (integral >  maxIntegral) integral =  maxIntegral;
    if (integral < -maxIntegral) integral = -maxIntegral;

    derivative = (error - lastError) / 0.020;
    lastError = error;

    //Can uncomment for debugging purposes
    /*Controller.Screen.clearScreen();
    Controller.Screen.setCursor(1, 1);
    Controller.Screen.print(inertialSensor.rotation(degrees));*/

    double power = kP * error + kI * integral + kD * derivative;

    if (power > 100) power = 100;
    if (power < -100) power = -100;

    spinLeftDT(power);
    spinRightDT(-power);

    vex::task::sleep(20);
  }

  Controller.Screen.print("done");
  Controller.Screen.print(targetAngle);

  stopDT();
}
namespace {
constexpr double testPidKP = 4.5; //3
constexpr double testPidKI = 0; //0.1
constexpr double testPidKD = 0.05; //-0.5
//long distance: kp 5.30 kd 0.15 ki 0


}

void displayTestPidGains() {
  Controller.Screen.clearLine(3);
  Controller.Screen.setCursor(3, 1);
  Controller.Screen.print("kP:%.2f kD:%.2f", testPidKP, testPidKD);
}

bool testPid(double targetInches, double timeSlice, double tolerance) {
  if (!std::isfinite(targetInches) || !std::isfinite(timeSlice) ||
      !std::isfinite(tolerance) || timeSlice <= 0 || tolerance < 0) {
    stopDT();
    printf("Drive PID: invalid target, time slice, or tolerance.\n");
    Controller.rumble("---");
    return false;
  }
  double targetHeading;
  if (!readPidHeading(targetHeading)) return false;
  double position;
  if (!readPidPosition(position)) return false;
  resetPidPosition();
  double error = targetInches;
  double integral = 0;
  double derivative = 0;
  double lastError = 0;
  vex::timer encoderDisplayTimer;
  bool firstEncoderDisplay = true;
  // vex::timer settleTimer;
  // bool settling = false;
  displayTestPidGains();

  while (true) {
  if (!readPidPosition(position)) return false;
  error = targetInches - position;
  if (firstEncoderDisplay || encoderDisplayTimer.time(msec) >= 100) {
    const double offset = readPositionOffset();
    double lfInches = degreesToInches(LeftFront.position(degrees)) - offset;
    double lbInches = degreesToInches(LeftBack.position(degrees)) - offset;
    double rfInches = degreesToInches(RightFront.position(degrees)) - offset;
    double rbInches = degreesToInches(RightBack.position(degrees)) - offset;

    Controller.Screen.clearLine(2);
    Controller.Screen.setCursor(2, 1);
    Controller.Screen.print("L:%.1f R:%.1f in",
                            (lfInches + lbInches) / 2.0,
                            (rfInches + rbInches) / 2.0);
    firstEncoderDisplay = false;
    encoderDisplayTimer.reset();
  }
  if (fabs(error) <= tolerance) {
    break;
  }
  /* Temporarily disabled: require 200 ms continuously within tolerance.
  if (fabs(error) <= tolerance) {
    if (!settling) {
      settleTimer.reset();
      settling = true;
    }
    if (settleTimer.time(msec) >= 200) {
      break;
    }
  }
  else {
    settling = false;
  }
  */

  //i term
  integral += error * timeSlice;
  //d term
  derivative = (error - lastError) / timeSlice;
  lastError = error;

  // out
  double power = testPidKP * error + testPidKI * integral + testPidKD * derivative;

  if (power > 100) power = 100;
  if (power < -100) power = -100;

  if (!spinPidWithHeading(power, targetHeading)) return false;
  wait(timeSlice, sec);

  }
  LeftDrive.stop(coast);
  RightDrive.stop(coast);
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Done: %.2f in", getCurrentPosition());
  return true;
}
void testTurnPid(double targetAngle, double timeSlice, double tolerance) {
  stopDT();
  if (!std::isfinite(targetAngle) || !std::isfinite(timeSlice) ||
      !std::isfinite(tolerance) || timeSlice <= 0 || tolerance < 0) {
    Controller.Screen.clearLine(2);
    Controller.Screen.setCursor(2, 1);
    Controller.Screen.print("Turn: invalid input");
    return;
  }
  double heading;
  if (!readPidHeading(heading)) return;

  const double kp = 1;
  const double ki = 0.0001;
  const double kd = 0.04;
  const double maxPower = 40;
  const double maxIntegral = 100;
  const double timeoutSeconds = 5;
  const double settleSeconds = 0.3;
  const double maxSettledSpeed = 3; // Degrees per second.

  inertialSensor.setRotation(0, degrees);
  double error = targetAngle - inertialSensor.rotation(degrees);
  double lastError = error;
  double integral = 0;
  int displayCounter = 0;
  vex::timer turnTimer;
  vex::timer settleTimer;
  bool settling = false;
  bool settled = false;

  while (!settled && turnTimer.time(sec) < timeoutSeconds) {
    if (!readPidHeading(heading)) return;
    error = targetAngle - heading;

    if (error * lastError < 0) integral = 0;
    integral += error * timeSlice;
    if (integral > maxIntegral) integral = maxIntegral;
    if (integral < -maxIntegral) integral = -maxIntegral;

    double derivative = (error - lastError) / timeSlice;
    lastError = error;
    double power = kp * error + ki * integral + kd * derivative;
    if (power > maxPower) power = maxPower;
    if (power < -maxPower) power = -maxPower;

    if (fabs(error) <= tolerance) {
      LeftDrive.stop(brake);
      RightDrive.stop(brake);
      if (fabs(derivative) <= maxSettledSpeed) {
        if (!settling) {
          settleTimer.reset();
          settling = true;
        }
        settled = settleTimer.time(sec) >= settleSeconds;
      }
      else {
        settling = false;
      }
    }
    else {
      settling = false;
      // Match motor turn direction to the inertial sensor's rotation sign.
      spinLeftDT(power);
      spinRightDT(-power);
    }

    if (settled) break;

    if (displayCounter++ % 5 == 0) {
      Controller.Screen.clearLine(2);
      Controller.Screen.setCursor(2, 1);
      Controller.Screen.print("Turn:%.1f E:%.1f",
                              inertialSensor.rotation(degrees), error);
    }

    wait(timeSlice, sec);
  }

  LeftDrive.stop(brake);
  RightDrive.stop(brake);
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  if (settled) {
    Controller.Screen.print("Turn done:%.1f", inertialSensor.rotation(degrees));
  }
  else {
    Controller.Screen.print("Turn timed out");
  }
  Controller.Screen.clearLine(3);
  Controller.Screen.setCursor(3, 1);
  Controller.Screen.print("Rotated:%.1f deg", inertialSensor.rotation(degrees));
}

double getCurrentPosition() {
  double leftAvg = (LeftFront.position(degrees) + LeftBack.position(degrees)) / 2.0;
  double rightAvg = (RightFront.position(degrees) + RightBack.position(degrees)) / 2.0;
  return degreesToInches((leftAvg + rightAvg) / 2.0) - readPositionOffset();
}

namespace {
bool formatMotorPosition(motor& device, char* text, size_t size) {
  if (!device.installed()) {
    snprintf(text, size, "MISSING");
    return false;
  }
  const double position = device.position(degrees);
  if (!std::isfinite(position)) {
    snprintf(text, size, "INVALID");
    return false;
  }
  snprintf(text, size, "%.1f", position);
  return true;
}

bool showDriveMotor(motor& device, const char* name, int y) {
  char position[20];
  char text[64];
  const bool valid = formatMotorPosition(device, position, sizeof(position));
  if (valid) {
    snprintf(text, sizeof(text), "%s: %s deg / %.2f in", name, position,
             degreesToInches(device.position(degrees)));
  }
  else {
    snprintf(text, sizeof(text), "%s: %s", name, position);
  }
  Brain.Screen.printAt(10, y, true, "%-46s", text);
  return valid;
}
}

void updateMotorDisplay() {
  Brain.Screen.printAt(10, 24, true, "Autonomous: motor measurements");
  const bool lfValid = showDriveMotor(LeftFront, "LF", 44);
  const bool lbValid = showDriveMotor(LeftBack, "LB", 64);
  const bool rfValid = showDriveMotor(RightFront, "RF", 84);
  const bool rbValid = showDriveMotor(RightBack, "RB", 104);
  char text[64];
  const double position = getCurrentPosition();
  if (lfValid && lbValid && rfValid && rbValid && std::isfinite(position)) {
    snprintf(text, sizeof(text), "Drive move: %.2f in", position);
  }
  else {
    snprintf(text, sizeof(text), "Drive move: feedback unavailable");
  }
  Brain.Screen.printAt(10, 128, true, "%-46s", text);

  const double heading = inertialSensor.rotation(degrees);
  if (!inertialSensor.installed()) {
    snprintf(text, sizeof(text), "IMU: MISSING");
  }
  else if (inertialSensor.isCalibrating()) {
    snprintf(text, sizeof(text), "IMU: CALIBRATING");
  }
  else if (!std::isfinite(heading)) {
    snprintf(text, sizeof(text), "IMU: INVALID");
  }
  else {
    snprintf(text, sizeof(text), "IMU rotation: %.1f deg", heading);
  }
  Brain.Screen.printAt(10, 148, true, "%-46s", text);

  char left[20];
  char right[20];
  formatMotorPosition(ArmLeft, left, sizeof(left));
  formatMotorPosition(ArmRight, right, sizeof(right));
  snprintf(text, sizeof(text), "Arm L:%s R:%s deg", left, right);
  Brain.Screen.printAt(10, 172, true, "%-46s", text);
  formatMotorPosition(claw, left, sizeof(left));
  snprintf(text, sizeof(text), "Claw: %s deg", left);
  Brain.Screen.printAt(10, 196, true, "%-46s", text);
  formatMotorPosition(toggleLeft, left, sizeof(left));
  formatMotorPosition(toggleRight, right, sizeof(right));
  snprintf(text, sizeof(text), "Toggle L:%s R:%s deg", left, right);
  Brain.Screen.printAt(10, 220, true, "%-46s", text);
}
