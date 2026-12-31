#include "vex.h"
#include "Drivetrain.h"
#include "AssistDrive.h"
#include "PID.h"

using namespace vex;

namespace {
constexpr double kDriverSteeringScale = 0.5;
double requestedSpeed = 0;
double requestedAngle = 0;
bool precisionMode = false;
bool previousBPressed = false;

double curveDriverInput(double input){
  return input * fabs(input) / 100.0;
}
}

void move(double speedPercent){
  if (!isfinite(speedPercent)){
    printf("Drivetrain: move speed must be finite; stopping.\n");
    requestedSpeed = 0;
    updateDrivetrain();
    return;
  }
  requestedSpeed = fmax(-100, fmin(100, speedPercent));
}

void turn(double angleDegrees){
  if (!isfinite(angleDegrees)){
    printf("Drivetrain: turn angle must be finite; stopping.\n");
    requestedSpeed = 0;
    requestedAngle = 0;
    updateDrivetrain();
    return;
  }
  requestedAngle = fmod(angleDegrees, 360);
}

void updateDrivetrain(){
  const double angleRadians = requestedAngle * M_PI / 180;
  const double straightVelocity = requestedSpeed * cos(angleRadians);
  const double turnVelocity = requestedSpeed * sin(angleRadians) * 0.7;
  double leftVelocity = straightVelocity + turnVelocity;
  double rightVelocity = straightVelocity - turnVelocity;
  const double peakVelocity = fmax(fabs(leftVelocity), fabs(rightVelocity));
  if (peakVelocity > 100){
    leftVelocity *= 100 / peakVelocity;
    rightVelocity *= 100 / peakVelocity;
  }
  const double speedScale = precisionMode ? 0.4 : 0.9;
  leftVelocity *= speedScale;
  rightVelocity *= speedScale;
  LeftDrive.spin(reverse, leftVelocity, percent);
  RightDrive.spin(reverse, rightVelocity, percent);
}

void arcadeDrive(){
  const bool bPressed = Controller.ButtonB.pressing();
  if(bPressed && !previousBPressed){
    precisionMode = !precisionMode;
  }
  previousBPressed = bPressed;

  double forwardInput = Controller.Axis3.position();
  double steeringInput = Controller.Axis1.position();
  if (fabs(forwardInput) < 5){
    forwardInput = 0;
  }
  if (fabs(steeringInput) < 5){
    steeringInput = 0;
  }
  if (steeringInput == 0 && forwardInput == 0){
    Drive.stop(hold);
  }
  driveInputs(curveDriverInput(forwardInput),
              curveDriverInput(steeringInput) * kDriverSteeringScale);
}

void driveInputs(double forwardInput, double steeringInput){
  const double magnitude = fmin(100, sqrt(forwardInput * forwardInput +
                                         steeringInput * steeringInput));
  const double angleDegrees = magnitude == 0 ? 0 :
      atan2(steeringInput, forwardInput) * 180 / M_PI;
  move(magnitude);
  turn(angleDegrees);
  updateDrivetrain();
}

int drivetrainTask(void* competition){
  auto& competitionState = *static_cast<vex::competition*>(competition);
  requestedSpeed = 0;
  requestedAngle = 0;
  assistReset();
  bool shortcutArmed = false;
  while(competitionState.isEnabled() && competitionState.isDriverControl()){
    const bool l1 = Controller.ButtonL1.pressing();
    const bool l2 = Controller.ButtonL2.pressing();
    if(!l1 && !l2){
      shortcutArmed = true;
    }
    if(l1 && l2 && shortcutArmed){
      shortcutArmed = false;
      if(abs(Controller.Axis3.position())<10 &&
         abs(Controller.Axis1.position())<10){
        assistReset();
        drivePID(24, 6, 0.15, 0.05, 5000, &competitionState);
        if(!competitionState.isEnabled() || !competitionState.isDriverControl()){
          break;
        }
      } else {
        printf("Driver PID move: center drive sticks, release both L buttons, and retry.\n");
        Controller.rumble("---");
      }
    }
    // The assist owns the drivetrain while it is aiming or approaching.
    if(!assistDrive()){
      arcadeDrive();
    }
    wait(20, msec);
  }
  Drive.stop(brake);
  return 0;
}
