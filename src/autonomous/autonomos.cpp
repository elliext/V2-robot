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
  if (!activeToggle(Competition, redAlliance, ToggleSide::Right)) {
    return;
  }
  Arm.spinFor(reverse, 170, degrees, 70, velocityUnits::pct, false);
  boomerang(-9,14.5,-43,6000,true,0.6,30);//30
  testPid(1, 0.02, 0.5,300);
  Arm.spinFor(forward, 210, degrees, 70, velocityUnits::pct, true);
  claw.spin(forward, 100, percent);

  
}

void rightWing(void) {
  if (!activeToggle(Competition, redAlliance, ToggleSide::Left)) {
    return;
  }
  Arm.spinFor(reverse, 250, degrees, 70, velocityUnits::pct, false);
  boomerang(9.95,13.20,40,6000,true,0.6,60);//30
  testPid(1, 0.02, 0.5,2500);
  Arm.spinFor(forward, 210, degrees, 70, velocityUnits::pct, false);
  claw.spin(reverse, 300, rpm);
  wait(1000, msec);
  claw.spin(forward, 100, percent);
  // wait(500, msec);
  // turnPID(3, 0.6, 0.0001, 0.1);
  // turnPID(-3, 0.6, 0.0001, 0.1);
  // drivePID(-3,4,0.0001,0.1);
  // drivePID(3,4,0.0001,0.1);
  // the one that works but no one likes for some reason boomerang(13,-10,13.5,6000,false,0,30); (aka takes too long)
  Arm.spinFor(reverse, 25, degrees, 20, velocityUnits::pct, false);
  boomerang(7.5,-25,12.8,3000,false,0.2,32);// original angle was 13.5 original speed was 30
  task clawRelease([]() {
    claw.spinFor(reverse, 4100, msec, 300, rpm);
    return 0;
  });
  drivePID(40,5,0.0001,0.2,5000);
  Arm.spinFor(reverse, 200, degrees, 50, velocityUnits::pct, false);
  turnPID(-122, 0.5, 0.0001, 0.1);
  drivePID(10,4,0.0001,0.1,2000);
  Arm.spinFor(forward, 120, degrees, 50, velocityUnits::pct, true);
  claw.spin(forward, 50,percent);
  drivePID(-10, 5, 0.0001, 0.2, 2000);

//  bool spinFor(
//  directionType dir,
//  double        time,
//  timeUnits     units,
//  double        velocity,
//  velocityUnits units_v );


  
  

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
