/*
 * Swing-side selection adapted from RW-Template's swing():
 * https://github.com/richardbwang/RW-Template/blob/c7e3f9962ce15858f0d8de81fe1890b7ba8b499c/src/motor-control.cpp
 *
 * MIT License
 * Copyright (c) 2025 Richard Wang
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "vex.h"
#include "SwingTurn.h"
#include "RobotDisplay.h"
#include <cmath>

using namespace vex;
extern vex::competition Competition;

namespace {
// Independent starting gains: percent/degree and percent/(degree/second).
constexpr double swingKP = 0.8;
constexpr double swingKD = 0.06;
constexpr double angleTolerance = 2;
constexpr double settledSpeed = 5;
constexpr double settleMs = 250;

bool fail(const char* reason) {
  Drive.stop(brake);
  printf("Swing: %s\n", reason);
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Swing: stopped");
  Controller.rumble("---");
  return false;
}

bool readHeading(double& heading) {
  if (!LeftFront.installed() || !LeftBack.installed() ||
      !RightFront.installed() || !RightBack.installed() ||
      !inertialSensor.installed() || inertialSensor.isCalibrating()) {
    return false;
  }
  heading = inertialSensor.rotation(degrees);
  return std::isfinite(heading);
}
}

bool swing(double angleDegrees, int driveDirection, double timeoutMs,
           double maxPower) {
  if (!std::isfinite(angleDegrees) ||
      (driveDirection != 1 && driveDirection != -1) ||
      !std::isfinite(timeoutMs) || timeoutMs <= 0 ||
      !std::isfinite(maxPower) || maxPower <= 0 || maxPower > 100) {
    return fail("invalid angle, direction (1/-1), timeout, or power (0..100).");
  }
  if (!Competition.isEnabled() || !Competition.isAutonomous()) {
    return fail("requires enabled autonomous mode.");
  }

  Drive.stop(brake);
  double startHeading;
  if (!readHeading(startHeading)) return fail("IMU or drive motors unavailable.");
  double previousHeading = startHeading;
  const bool holdRight = (angleDegrees >= 0) == (driveDirection == 1);
  bool settling = false;
  timer elapsed;
  timer stepTimer;
  timer settleTimer;

  while (true) {
    if (!Competition.isEnabled() || !Competition.isAutonomous()) {
      return fail("cancelled by competition mode change.");
    }
    if (elapsed.time(msec) >= timeoutMs) return fail("timed out.");
    double heading;
    if (!readHeading(heading)) return fail("IMU or drive motor feedback lost.");

    const double dt = std::fmax(0.005, std::fmin(0.1, stepTimer.time(sec)));
    stepTimer.reset();
    const double error = angleDegrees - (heading - startHeading);
    const double rate = (heading - previousHeading) / dt;
    previousHeading = heading;
    const double output = swingKP * error - swingKD * rate;
    if (!std::isfinite(output)) return fail("non-finite motion calculation.");
    const double power = std::fmax(-maxPower, std::fmin(maxPower, output));

    if (std::fabs(error) <= angleTolerance && std::fabs(rate) <= settledSpeed) {
      Drive.stop(hold);
      if (!settling) {
        settleTimer.reset();
        settling = true;
      }
      if (settleTimer.time(msec) >= settleMs) {
        logAutonAction("Swing", angleDegrees, "degrees");
        return true;
      }
    }
    else {
      settling = false;
      // Positive left travel (or negative right travel) turns clockwise.
      if (holdRight) {
        RightDrive.stop(hold);
        LeftDrive.spin(reverse, power, percent);
      }
      else {
        LeftDrive.stop(hold);
        RightDrive.spin(reverse, -power, percent);
      }
    }
    wait(20, msec);
  }
}
