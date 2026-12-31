#include "vex.h"
#include "Hugging.h"
#include "RobotDisplay.h"
#include <cmath>

using namespace vex;
extern vex::competition Competition;

namespace {
constexpr double startupMs = 300;
constexpr double contactMs = 400;
constexpr double wigglePeriodMs = 400;
constexpr double loopMs = 20;
constexpr double pi = 3.14159265358979323846;

bool fail(const char* reason) {
  Drive.stop(brake);
  printf("Hugging: %s\n", reason);
  Controller.Screen.clearLine(2);
  Controller.Screen.setCursor(2, 1);
  Controller.Screen.print("Hugging: stopped");
  Controller.rumble("---");
  return false;
}

bool readLoad(double& minCurrent, double& maxSpeed, double& maxVoltage) {
  motor* motors[] = {&LeftFront, &LeftBack, &RightFront, &RightBack};
  for (int i = 0; i < 4; ++i) {
    if (!motors[i]->installed()) return false;
    const double current = motors[i]->current(amp);
    const double speed = motors[i]->velocity(rpm);
    const double voltage = motors[i]->voltage(volt);
    if (!std::isfinite(current) || current < 0 ||
        !std::isfinite(speed) || !std::isfinite(voltage)) {
      return false;
    }
    minCurrent = i == 0 ? current : std::fmin(minCurrent, current);
    maxSpeed = i == 0 ? std::fabs(speed) : std::fmax(maxSpeed, std::fabs(speed));
    maxVoltage = i == 0 ? std::fabs(voltage) :
        std::fmax(maxVoltage, std::fabs(voltage));
  }
  return true;
}
}

bool hugging(double timeoutMs, double maxPower, double contactCurrentAmps,
             double maxContactSpeedRpm) {
  if (!std::isfinite(timeoutMs) || timeoutMs <= 0 ||
      !std::isfinite(maxPower) || maxPower <= 0 || maxPower > 100 ||
      !std::isfinite(contactCurrentAmps) || contactCurrentAmps <= 0 ||
      !std::isfinite(maxContactSpeedRpm) || maxContactSpeedRpm <= 0) {
    return fail("invalid timeout, power (0..100), current, or speed threshold.");
  }
  if (!Competition.isEnabled() || !Competition.isAutonomous()) {
    return fail("requires enabled autonomous mode.");
  }

  Drive.stop(brake);
  timer elapsed;
  timer contactTimer;
  timer printTimer;
  bool confirming = false;
  double peakVoltage = 0;

  while (true) {
    if (!Competition.isEnabled() || !Competition.isAutonomous()) {
      return fail("cancelled by competition mode change.");
    }
    const double nowMs = elapsed.time(msec);
    if (nowMs >= timeoutMs) return fail("timed out without confirmed contact.");

    double minCurrent, maxSpeed, maxVoltage;
    if (!readLoad(minCurrent, maxSpeed, maxVoltage)) {
      return fail("drive motor feedback unavailable or invalid.");
    }
    peakVoltage = std::fmax(peakVoltage, maxVoltage);
    if (printTimer.time(msec) >= 200) {
      printf("Hugging: min current %.2f A, max speed %.1f rpm, peak %.2f V.\n",
             minCurrent, maxSpeed, peakVoltage);
      printTimer.reset();
    }

    const bool contact = nowMs >= startupMs &&
        minCurrent >= contactCurrentAmps && maxSpeed <= maxContactSpeedRpm;
    if (contact) {
      if (!confirming) {
        contactTimer.reset();
        confirming = true;
      }
      if (contactTimer.time(msec) >= contactMs) {
        // Brake rather than actively holding against the goal after contact.
        Drive.stop(brake);
        logAutonAction("Hugging: contact");
        return true;
      }
    }
    else {
      confirming = false;
    }

    // Both sides stay forward; the stronger side alternates every half-cycle.
    const double wiggle = 0.25 * std::sin(2 * pi * nowMs / wigglePeriodMs);
    const double maxVoltageCommand = 12 * maxPower / 100;
    LeftDrive.spin(reverse, maxVoltageCommand * (0.75 + wiggle), volt);
    RightDrive.spin(reverse, maxVoltageCommand * (0.75 - wiggle), volt);
    wait(loopMs, msec);
  }
}
