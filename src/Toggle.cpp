#include "vex.h"
#include "Toggle.h"
#include "auton-selector.h"
#include "RobotDisplay.h"
#include <initializer_list>

using namespace vex;
namespace {
// ---- Optical tuning. Measured on robot: yellow 21-42, blue OK in 180-260.
// Verify red with the controller readout and move kRedHi/kRedLo if needed. ----
constexpr double kLightPowerPct      = 100;   // 100% washes out glossy plastic
constexpr int    kProximityThreshold = 40;   // 0-255; lower = triggers farther away
constexpr double kRedLo    = 350, kRedHi    = 24;   // wraps around 0
constexpr double kYellowLo = 24,  kYellowHi = 70;
constexpr double kBlueLo   = 100, kBlueHi   = 350;
constexpr int kTargetStableMs = 100;
constexpr int kTargetOverrunMs = 30;
constexpr int kToggleLoopMs = 10;

struct activeSideState {
  bool trackingTarget = false;
  bool brakingTarget = false;
  timer targetTimer;
};


bool isRed(double h)    { return h >= kRedLo || h <= kRedHi; }
bool isYellow(double h) { return h >= kYellowLo && h <= kYellowHi; }
bool isBlue(double h)   { return h >= kBlueLo && h <= kBlueHi; }


const char* colorName(double h){
  if(isRed(h))    return "R";
  if(isBlue(h))   return "B";
  if(isYellow(h)) return "Y";
  return "?";
}


void showOpticalSensor(optical& sensor, int line, const char* side, char* previous,
                       bool showBrain, bool forceRefresh){
  char text[64];
  const int brainY = line == 1 ? 84 : 156;
  const char* name = line == 1 ? "Left" : "Right";
  if(!sensor.installed()){
    snprintf(text, sizeof(text), "%s: sensor missing", side);
    if(showBrain){
      char detail[64];
      snprintf(detail, sizeof(detail), "%s optical: sensor missing", name);
      Brain.Screen.printAt(10, brainY, true, "%-46s", detail);
      Brain.Screen.printAt(10, brainY + 24, true, "%-46s", "");
    }
  }
  else{
    const double hue = sensor.hue();
    const bool near = sensor.isNearObject();
    snprintf(text, sizeof(text), "%s H:%3.0f %s Near:%s", side, hue, colorName(hue),
             near ? "Y" : "N");
    if(showBrain){
      char detail[64];
      snprintf(detail, sizeof(detail), "%s optical: hue %.1f  color %s",
               name, hue, colorName(hue));
      Brain.Screen.printAt(10, brainY, true, "%-46s", detail);
      snprintf(detail, sizeof(detail), "Brightness: %.1f%%  Near object: %s",
               sensor.brightness(), near ? "YES" : "NO");
      Brain.Screen.printAt(10, brainY + 24, true, "%-46s", detail);
    }
  }
  if(!forceRefresh && strcmp(text, previous)==0){
    return;
  }
  Controller.Screen.setCursor(line,1);
  Controller.Screen.print("%-20s", text);
  strcpy(previous, text);
}


bool updateActiveSide(motor& toggleMotor, optical& sensor, bool redAlliance,
                      activeSideState& state){
  const double hue = sensor.hue();
  const bool targetColor = redAlliance ? isRed(hue) : isBlue(hue);
  if(sensor.isNearObject() && targetColor){
    if(!state.trackingTarget){
      state.targetTimer.reset();
      state.trackingTarget = true;
      state.brakingTarget = false;
    }
    if(!state.brakingTarget){
      if(state.targetTimer.time(msec) < kTargetOverrunMs){
        toggleMotor.spin(reverse,100,percent);
        return false;
      }
      state.brakingTarget = true;
      state.targetTimer.reset();
    }
    toggleMotor.stop(brake);
    return state.targetTimer.time(msec) >= kTargetStableMs;
  }
  state.trackingTarget = false;
  // Keep turning until we SEE our color. Do not pause on proximity flicker;
  // the auton timeout / driver button release is the safety net.
  toggleMotor.spin(reverse,100,percent);
  return false;
}


void stopActiveToggle(brakeType mode = coast){
  toggleLeft.stop(mode);
  toggleRight.stop(mode);
  // LEDs intentionally stay on so the controller readout matches the loop.
}
}  // namespace


void enableToggleLights(){
  static bool lightsOn = false;
  for(optical* s : {&toggleOpticalRight, &toggleOpticalLeft}){
    s->objectDetectThreshold(kProximityThreshold);
    s->setLightPower(kLightPowerPct, percent);
    s->setLight(ledState::on);
  }
  if(!lightsOn){
    wait(150, msec);   // let one integration window finish with the LED on
    lightsOn = true;
  }
}


void updateOpticalDisplay(bool showBrain, bool forceRefresh){
  static timer displayTimer;
  static bool firstUpdate = true;
  static char previousLeft[64] = "";
  static char previousRight[64] = "";
  if(!forceRefresh && !firstUpdate && displayTimer.time(msec) < 100){
    return;
  }
  firstUpdate = false;
  displayTimer.reset();
  if(showBrain){
    Brain.Screen.printAt(10, 24, true, "Driver: optical sensors");
    Brain.Screen.printAt(10, 48, true, "Target alliance: %-4s", redAlliance ? "RED" : "BLUE");
    Brain.Screen.printAt(10, 220, true, "Colors: R=red B=blue Y=yellow ?=unknown");
  }
  showOpticalSensor(toggleOpticalLeft,1,"L",previousLeft,showBrain,forceRefresh);
  showOpticalSensor(toggleOpticalRight,2,"R",previousRight,showBrain,forceRefresh);
}

bool activeToggle(vex::competition& competitionState, bool redAlliance,
                  ToggleSide side){
  const double TIMEOUT_MS = 2000;
  const bool useLeft = side != ToggleSide::Right;
  const bool useRight = side != ToggleSide::Left;
  stopActiveToggle();
  if(!competitionState.isEnabled() || !competitionState.isAutonomous()){
    printf("Active toggle: requires enabled autonomous mode.\n");
    return false;
  }
  if((useRight && !toggleOpticalRight.installed()) ||
     (useLeft && !toggleOpticalLeft.installed())){
    printf("Active toggle: required optical sensor missing.\n");
    Controller.rumble("---");
    return false;
  }
  enableToggleLights();
  timer toggleTimer;
  toggleTimer.reset();
  bool leftCompleted = false;
  bool rightCompleted = false;
  activeSideState leftState;
  activeSideState rightState;
  while(competitionState.isEnabled() && competitionState.isAutonomous() &&
        toggleTimer.time(msec) < TIMEOUT_MS){
    if((useRight && !toggleOpticalRight.installed()) ||
       (useLeft && !toggleOpticalLeft.installed())){
      stopActiveToggle();
      printf("Active toggle: optical sensor disconnected.\n");
      Controller.rumble("---");
      return false;
    }
    if(useLeft){
      leftCompleted = updateActiveSide(toggleLeft, toggleOpticalLeft,
                                      redAlliance, leftState);
    }
    if(useRight){
      rightCompleted = updateActiveSide(toggleRight, toggleOpticalRight,
                                       redAlliance, rightState);
    }
    if((!useLeft || leftCompleted) && (!useRight || rightCompleted)){
      stopActiveToggle(brake);
      logAutonAction(side == ToggleSide::Left ? "Left toggle: complete" :
                     side == ToggleSide::Right ? "Right toggle: complete" :
                     "Both toggles: complete");
      return true;
    }
    wait(kToggleLoopMs,msec);
  }
  stopActiveToggle();
  printf("Active toggle: %s; left %s, right %s.\n",
         competitionState.isEnabled() && competitionState.isAutonomous() ?
             "timed out" : "autonomous ended",
         !useLeft ? "skipped" : leftCompleted ? "complete" : "incomplete",
         !useRight ? "skipped" : rightCompleted ? "complete" : "incomplete");
  Controller.rumble("---");
  return false;
}

void passiveToggleing(){
  // Passive toggle skeleton only; no optical sensor is configured yet.

  // TODO: Declare/configure an optical sensor named toggleOptical in robot-config.
  // TODO: Tune hue ranges, lighting, push speed, and timeout on the robot.
  // Call only from autonomous, with no other task commanding the drivetrain.
  //
  // bool passiveToggle(bool redAlliance) {
  //   const double pushSpeedPercent = 20;
  //   const double timeoutMs = 3000;
  //   timer pushTimer;
  //   toggleOptical.setLightPower(50, percent);
  //   toggleOptical.setLight(ledState::on);
  //   pushTimer.reset();
  //
  //   while (pushTimer.time(msec) < timeoutMs) {
  //     const double hue = toggleOptical.hue();
  //     const bool seesRed = hue < 30 || hue > 330;
  //     const bool seesBlue = hue >= 180 && hue <= 260;
  //     const bool matchesAlliance = redAlliance ? seesRed : seesBlue;
  //     if (toggleOptical.isNearObject() && matchesAlliance) {
  //       Drive.stop(brake);
  //       toggleOptical.setLight(ledState::off);
  //       return true;
  //     }
  //
  //     Push the passive mechanism with the drivetrain, not the toggle motor.
  //     Drive.spin(reverse, pushSpeedPercent, percent);
  //     wait(20, msec);
  //   }
  //
  //   Drive.stop(brake);
  //   toggleOptical.setLight(ledState::off);
  //   printf("Passive toggle: timed out before detecting alliance color.\n");
  //   return false;
}

void motorizedToggleing(bool resetHold){
  static bool opticalActive = false;
  static activeSideState leftState;
  static activeSideState rightState;
  static bool sensorFault = false;
  if(resetHold || !Controller.ButtonA.pressing() ||
     Controller.ButtonX.pressing()){
    opticalActive = false;
    leftState.trackingTarget = false;
    rightState.trackingTarget = false;
    sensorFault = false;
    stopActiveToggle();
  }
  if(resetHold){
    return;
  }
  if (Controller.ButtonX.pressing()){
    toggleLeft.spin(reverse,100,percent);
    toggleRight.spin(reverse,100,percent);
  }
  else if(Controller.ButtonA.pressing()){
    if(sensorFault){
      return;
    }
    if(!toggleOpticalRight.installed() || !toggleOpticalLeft.installed()){
      stopActiveToggle();
      sensorFault = true;
      printf("Driver active toggle: optical sensor missing on port 5 or 15; release A to retry.\n");
      Controller.rumble("---");
      return;
    }
    if(!opticalActive){
      enableToggleLights();
      opticalActive = true;
    }
    updateActiveSide(toggleLeft, toggleOpticalLeft, redAlliance, leftState);
    updateActiveSide(toggleRight, toggleOpticalRight, redAlliance, rightState);
  }
}


int toggleTask(void* competition){
  auto& competitionState = *static_cast<vex::competition*>(competition);
  motorizedToggleing(true);
  while(competitionState.isEnabled() && competitionState.isDriverControl()){
    motorizedToggleing();
    wait(kToggleLoopMs, msec);
  }
  motorizedToggleing(true);
  return 0;
}
