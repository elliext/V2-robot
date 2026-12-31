#include "vex.h"
#include "RobotDisplay.h"
#include "AIVision.h"
#include "Toggle.h"

using namespace vex;

extern vex::competition Competition;

namespace {
constexpr int maxAutonLines = 8;
char autonLines[maxAutonLines][64] = {};
char controllerAutonLines[maxAutonLines][21] = {};
int autonLineCount = 0;
bool retainAutonDisplay = false;
mutex autonDisplayMutex;

void drawAutonDisplay() {
  Brain.Screen.printAt(10, 24, true, "Autonomous: completed actions");
  for (int i = 0; i < maxAutonLines; ++i) {
    Brain.Screen.printAt(10, 48 + i * 24, true, "%-46s",
                         i < autonLineCount ? autonLines[i] : "");
  }
}

void drawControllerAutonDisplay() {
  const int first = autonLineCount > 3 ? autonLineCount - 3 : 0;
  for (int line = 1; line <= 3; ++line) {
    const int index = first + line - 1;
    Controller.Screen.clearLine(line);
    Controller.Screen.setCursor(line, 1);
    if (index < autonLineCount) {
      Controller.Screen.print("%s", controllerAutonLines[index]);
    }
  }
}
}

void resetAutonDisplay() {
  autonDisplayMutex.lock();
  autonLineCount = 0;
  retainAutonDisplay = true;
  Brain.Screen.clearScreen();
  drawAutonDisplay();
  drawControllerAutonDisplay();
  autonDisplayMutex.unlock();
}

void logAutonAction(const char* action, double value, const char* units) {
  if (!Competition.isEnabled() || !Competition.isAutonomous()) return;
  autonDisplayMutex.lock();
  if (autonLineCount == maxAutonLines) {
    for (int i = 1; i < maxAutonLines; ++i) {
      strcpy(autonLines[i - 1], autonLines[i]);
      strcpy(controllerAutonLines[i - 1], controllerAutonLines[i]);
    }
    --autonLineCount;
  }
  if (units) {
    snprintf(autonLines[autonLineCount], sizeof(autonLines[0]),
             "%s: %.2f %s", action, value, units);
    snprintf(controllerAutonLines[autonLineCount], sizeof(controllerAutonLines[0]),
             "%s: %.1f %s", action, value, strcmp(units, "inches") == 0 ? "in" : "deg");
  }
  else {
    snprintf(autonLines[autonLineCount], sizeof(autonLines[0]), "%s", action);
    snprintf(controllerAutonLines[autonLineCount], sizeof(controllerAutonLines[0]),
             "%s", action);
  }
  ++autonLineCount;
  drawAutonDisplay();
  drawControllerAutonDisplay();
  autonDisplayMutex.unlock();
}

void updateRobotDisplay(vex::competition& competitionState) {
  enum class DisplayMode { Disabled, Driver, DriverOptical, Autonomous };
  static DisplayMode previousMode = DisplayMode::Disabled;
  autonDisplayMutex.lock();
  if (competitionState.isEnabled() && competitionState.isDriverControl()) {
    retainAutonDisplay = false;
  }
  const DisplayMode mode = !competitionState.isEnabled() ?
      (retainAutonDisplay ? DisplayMode::Autonomous : DisplayMode::Disabled) :
      competitionState.isAutonomous() ? DisplayMode::Autonomous :
      Controller.ButtonA.pressing() ? DisplayMode::DriverOptical : DisplayMode::Driver;
  const bool modeChanged = mode != previousMode;
  if (modeChanged) {
    Brain.Screen.clearScreen();
    if (previousMode == DisplayMode::DriverOptical &&
        mode != DisplayMode::Autonomous) {
      Controller.Screen.clearLine(1);
      Controller.Screen.clearLine(2);
    }
    previousMode = mode;
  }
  if (mode == DisplayMode::Autonomous) {
    drawAutonDisplay();
  }
  autonDisplayMutex.unlock();
  if (mode == DisplayMode::Autonomous) {
    return;
  }
  if (mode == DisplayMode::DriverOptical) {
    updateOpticalDisplay(true, modeChanged);
  }
  else if (mode == DisplayMode::Disabled) {
    updateAIVisionDisplay();
  }
  else if (modeChanged) {
    Brain.Screen.printAt(10, 24, true, "Driver control");
    Brain.Screen.printAt(10, 48, true, "Hold A to display optical sensors");
  }
}
