#include "vex.h"
#include "PID.h"
#include <cmath>

using namespace vex;

namespace {
double positionOffsetInches = 0;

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
  positionOffsetInches += getCurrentPosition();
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
  Brain.Screen.setCursor(7, 1);
  Brain.Screen.print("PID stopped: IMU not ready                 ");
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
  int displayCounter = 0;

  Controller.Screen.clearLine(1);
  Controller.Screen.setCursor(1, 1);
  Controller.Screen.print("Drive P:%.6g", kP);

  while (fabs(error) > 0.5) { //Keep running until you’re within 0.5 inches of your target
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
    if (fabs(error) <= 0.5) break;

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

    if (displayCounter++ % 5 == 0) {
      Controller.Screen.clearLine(2);
      Controller.Screen.setCursor(2, 1);
      Controller.Screen.print("Output:%.6g%%", power);
    }

    if (!spinPidWithHeading(power, targetHeading)) return false;

    task::sleep(20); // small loop delay
  }

  stopDT();
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Drive done");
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
    double lfInches = degreesToInches(LeftFront.position(degrees)) - positionOffsetInches;
    double lbInches = degreesToInches(LeftBack.position(degrees)) - positionOffsetInches;
    double rfInches = degreesToInches(RightFront.position(degrees)) - positionOffsetInches;
    double rbInches = degreesToInches(RightBack.position(degrees)) - positionOffsetInches;

    Controller.Screen.clearLine(2);
    Controller.Screen.setCursor(2, 1);
    Controller.Screen.print("L:%.1f R:%.1f in",
                            (lfInches + lbInches) / 2.0,
                            (rfInches + rbInches) / 2.0);
    Brain.Screen.setCursor(5, 1);
    Brain.Screen.print("LF:%.2f LB:%.2f in          ", lfInches, lbInches);
    Brain.Screen.setCursor(6, 1);
    Brain.Screen.print("RF:%.2f RB:%.2f in          ", rfInches, rbInches);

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
  return degreesToInches((leftAvg + rightAvg) / 2.0) - positionOffsetInches;
}
