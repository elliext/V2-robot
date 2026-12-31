/*
 * Moving-carrot geometry adapted from RW-Template's boomerang():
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
#include "Boomerang.h"
#include "EncoderOdom.h"
#include "RobotDisplay.h"
#include <cmath>

using namespace vex;
extern vex::competition Competition;

namespace {
constexpr double pi = 3.141592653589793;
// Independent starting gains: output percent per inch/degree and per unit/second.
constexpr double distanceKP = 6;
constexpr double distanceKD = 0.25;
constexpr double headingKP = 0.8;
constexpr double headingKD = 0.08; //0.07
constexpr double slewPercentPerSecond = 100;
constexpr double positionTolerance = 0.75;
constexpr double headingTolerance = 2;
constexpr double settleMs = 250;

double clamp(double value, double limit) {
  return std::fmax(-limit, std::fmin(limit, value));
}

bool fail(const char* reason) {
  Drive.stop(brake);
  printf("Boomerang: %s\n", reason);
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Boomerang: stopped");
  Controller.rumble("---");
  return false;
}

bool readPose(EncoderOdom& odom, EncoderPose& pose) {
  if (!LeftFront.installed() || !LeftBack.installed() ||
      !RightFront.installed() || !RightBack.installed() ||
      !std::isfinite(LeftBack.position(degrees)) ||
      !std::isfinite(RightBack.position(degrees)) || !odom.update()) {
    return false;
  }
  pose = odom.getPose();
  return std::isfinite(pose.x) && std::isfinite(pose.y) &&
         std::isfinite(pose.headingDegrees);
}
}

bool boomerang(double x, double y, double headingDegrees, double timeoutMs,
               bool forwards, double lead, double maxPower) {
  if (!std::isfinite(x) || !std::isfinite(y) ||
      !std::isfinite(std::hypot(x, y)) || !std::isfinite(headingDegrees) ||
      !std::isfinite(timeoutMs) || timeoutMs <= 0 ||
      !std::isfinite(lead) || lead < 0 || lead > 0.6 ||
      !std::isfinite(maxPower) || maxPower <= 0 || maxPower > 100) {
    return fail("invalid target, timeout, lead (0..0.6), or power (0..100).");
  }
  if (!Competition.isEnabled() || !Competition.isAutonomous()) {
    return fail("requires enabled autonomous mode.");
  }

  Drive.stop(brake);
  EncoderOdom odom;
  if (!odom.reset(0, 0, 0)) return fail("IMU or encoder feedback unavailable.");
  EncoderPose pose;
  if (!readPose(odom, pose)) return fail("IMU or encoder feedback unavailable.");

  const double targetHeading = std::remainder(headingDegrees, 360.0);
  const double direction = forwards ? 1 : -1;
  const double approachAngle = (targetHeading + (forwards ? 0 : 180)) * pi / 180;
  double previousDistance = 0;
  double previousHeadingError = 0;
  double previousLeft = 0;
  double previousRight = 0;
  bool firstStep = true;
  bool aligning = false;
  bool settling = false;
  timer elapsed;
  timer stepTimer;
  timer settleTimer;

  while (true) {
    if (!Competition.isEnabled() || !Competition.isAutonomous()) {
      return fail("cancelled by competition mode change.");
    }
    if (elapsed.time(msec) >= timeoutMs) return fail("timed out.");
    if (!readPose(odom, pose)) return fail("IMU or encoder feedback lost.");

    const double dt = std::fmax(0.005, std::fmin(0.1, stepTimer.time(sec)));
    stepTimer.reset();
    const double distance = std::hypot(x - pose.x, y - pose.y);
    const double finalError = std::remainder(targetHeading - pose.headingDegrees, 360.0);
    const double carrotX = x - distance * std::sin(approachAngle) * lead;
    const double carrotY = y - distance * std::cos(approachAngle) * lead;
    const double carrotDistance = std::hypot(carrotX - pose.x, carrotY - pose.y);

    // Finish heading only once position is reached, rather than RW's early exit.
    const bool wasAligning = aligning;
    if (distance <= positionTolerance) aligning = true;
    else if (distance > positionTolerance * 1.5) aligning = false;
    if (aligning != wasAligning) firstStep = true;

    const double desiredHeading = aligning ? targetHeading :
        std::atan2(carrotX - pose.x, carrotY - pose.y) * 180 / pi +
        (forwards ? 0 : 180);
    const double headingError =
        std::remainder(desiredHeading - pose.headingDegrees, 360.0);
    const double distanceRate = firstStep ? 0 : (carrotDistance - previousDistance) / dt;
    const double headingRate = firstStep ? 0 :
        std::remainder(headingError - previousHeadingError, 360.0) / dt;
    const double drive = aligning ? 0 :
        direction * std::fmax(0.0, distanceKP * carrotDistance + distanceKD * distanceRate) *
        std::fmax(0.0, std::cos(headingError * pi / 180));
    const double turn = headingKP * headingError + headingKD * headingRate;
    double left = drive + turn;
    double right = drive - turn;
    if (!std::isfinite(left) || !std::isfinite(right)) {
      return fail("non-finite motion calculation.");
    }
    const double peak = std::fmax(std::fabs(left), std::fabs(right));
    if (peak > maxPower) {
      left *= maxPower / peak;
      right *= maxPower / peak;
    }
    left = previousLeft + clamp(left - previousLeft, slewPercentPerSecond * dt);
    right = previousRight + clamp(right - previousRight, slewPercentPerSecond * dt);

    if (distance <= positionTolerance && std::fabs(finalError) <= headingTolerance) {
      Drive.stop(hold);
      left = 0;
      right = 0;
      if (!settling) {
        settleTimer.reset();
        settling = true;
      }
      if (settleTimer.time(msec) >= settleMs) {
        printf("Boomerang complete: x=%.2f y=%.2f heading=%.2f\n",
               pose.x, pose.y, pose.headingDegrees);
        logAutonAction("Boomerang: complete");
        return true;
      }
    }
    else {
      settling = false;
      // Match the existing drivetrain: reverse motor rotation is forward travel.
      LeftDrive.spin(reverse, left, percent);
      RightDrive.spin(reverse, right, percent);
    }
    previousLeft = left;
    previousRight = right;
    previousDistance = carrotDistance;
    previousHeadingError = headingError;
    firstStep = false;
    wait(20, msec);
  }
}
