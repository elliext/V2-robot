#include "vex.h"
#include "RobotDisplay.h"
#include "AIVision.h"
#include "PID.h"
#include "Toggle.h"

using namespace vex;

void updateRobotDisplay(vex::competition& competitionState) {
  enum class DisplayMode { Disabled, Driver, Autonomous };
  static DisplayMode previousMode = DisplayMode::Disabled;
  const DisplayMode mode = !competitionState.isEnabled() ? DisplayMode::Disabled :
      competitionState.isAutonomous() ? DisplayMode::Autonomous : DisplayMode::Driver;
  const bool modeChanged = mode != previousMode;
  if (modeChanged) {
    Brain.Screen.clearScreen();
    if (mode != DisplayMode::Autonomous) {
      Controller.Screen.clearLine(1);
      Controller.Screen.clearLine(2);
    }
    previousMode = mode;
  }
  if (mode == DisplayMode::Autonomous) {
    updateMotorDisplay();
  }
  else {
    updateOpticalDisplay(mode == DisplayMode::Driver, modeChanged);
    if (mode == DisplayMode::Disabled) {
      updateAIVisionDisplay();
    }
  }
}
