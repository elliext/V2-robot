#include "vex.h"
#include "RobotDisplay.h"
#include "AIVision.h"
#include "PID.h"
#include "Toggle.h"

using namespace vex;

void updateRobotDisplay(vex::competition& competitionState) {
  enum class DisplayMode { Disabled, Driver, DriverOptical, Autonomous };
  static DisplayMode previousMode = DisplayMode::Disabled;
  const DisplayMode mode = !competitionState.isEnabled() ? DisplayMode::Disabled :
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
    updateMotorDisplay();
  }
  else if (mode == DisplayMode::DriverOptical) {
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
