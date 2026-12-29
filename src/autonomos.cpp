#include "vex.h"
#include "functions.h"
#include "PID.h"
#include "auton-selector.h"
#include "autonomos.h"
#include "Toggle.h"
#include "RobotDisplay.h"
#include "Boomerang.h"
#include "SwingTurn.h"
#include "Hugging.h"

using namespace vex;
extern vex::competition Competition;

bool activeToggle(){
  return activeToggle(Competition, redAlliance);
}

void pickUpPin(void) {
  claw.spinFor(forward, 800 , msec, 300, rpm);
  claw.stop(hold);
  Arm.spin(reverse, 90, percent);
  wait(450, msec);
  Arm.stop(brake);
  
}

void scoreLeftAllianceGoal(void) {
  pickUpPin();
  drivePID(-10, 20, 1);
  Arm.spin(forward, 85, percent);
  wait(650, msec);
  claw.spinFor(reverse, 600 , msec, 300, rpm);
}

void scoreRightAllianceGoal(void) {
  pickUpPin();
  drivePID(-10, 20, 1);
  Arm.spin(forward, 85, percent);
  wait(650, msec);
  claw.spinFor(reverse, 600 , msec, 300, rpm);
}
void leftWing(void) {
  // if (!activeToggle(Competition, redAlliance, ToggleSide::Left)) {
  //   return;
  // }
  turnPID(40, 0.8, 0.0001, 0.1);
  Arm.spinFor(reverse, 200, degrees, 90, velocityUnits::pct, false);
  boomerang(0,24,0,6000,true,0,30);
  // testPid(17, 0.02, 0.1);
  
}

void rightWing(void) {
  if (!activeToggle(Competition, redAlliance, ToggleSide::Left)) {
    return;
  }
  Arm.spinFor(reverse, 300, degrees, 70, velocityUnits::pct, false);
  boomerang(9.83,13.20,40,6000,true,0.6,60);//30
  testPid(1, 0.02, 0.5,3000);
  Arm.spinFor(forward, 270, degrees, 70, velocityUnits::pct, false);
  claw.spin(reverse, 300, rpm);
  wait(1000, msec);
  claw.spin(forward, 300, rpm);
  wait(500, msec);
  drivePID(-3,4,0.0001,0.1);
  drivePID(3,4,0.0001,0.1);
  // boomerang(0,-5,0,6000,false,0.4,30);

  
  

}
//Spin for sintax:
// bool spinFor(
//  directionType dir,
//  double        rotation,
//  rotationUnits units,
//  double        velocity,
//  velocityUnits units_v,
//  bool          waitForCompletion = true );

/*---------------------------------------------------------------------------*/
/*                                                                           */
/*                              Autonomous Task                              */
/*                                                                           */
/*  This task is used to control your robot during the autonomous phase of   */
/*  a VEX Competition.                                                       */
/*                                                                           */
/*  You must modify the code to add your own robot specific commands here.   */
/*---------------------------------------------------------------------------*/

void autonomous(void) {
  resetAutonDisplay();
  Controller.Screen.clearLine(1);
  Controller.Screen.clearLine(2);
  switch(selectedWing) {
    case AutonWing::Right:
      rightWing();
      break;
    case AutonWing::Left:
      leftWing();
      break;
    default:
      Drive.stop(brake);
      printf("Autonomous: invalid wing selection %d.\n", static_cast<int>(selectedWing));
      Controller.rumble("---");
      return;
  }
}
