#include "PID.h"
#include "vex.h"
#include "robot-config.h"
void drivePID(double target, double maxIntegral, double tolerance,
              vex::competition* driverControl){
  if(!LeftBack.installed() || !RightBack.installed()){
    Drive.stop(brake);
    printf("Drive PID: both back drivetrain motors are required for distance feedback.\n");
    Controller.rumble("---");
    return;
  }
  
  //Initialize remaining variables
  double error = target;

  double derivative = 0;
  double integral = 0;
  double lastError = error;
  double total = 0;

  double kP = 6; //3.4
  double kI = 0.0; //0.7
  double kD = 0.0; //0.008

  const double GEAR_RATIO = (double) 5/3;
  const double WHEEL_CIRCUMFERENCE = 3.25* M_PI;
  LeftBack.setPosition(0,degrees);
  RightBack.setPosition(0,degrees);
  timer driveTimer;
  //Main loop, when the robot is more than the desired distance from the target
  while(fabs(error)>tolerance){
    if(driverControl &&
       (!driverControl->isEnabled() || !driverControl->isDriverControl() ||
        abs(Controller.Axis3.position())>=10 ||
        abs(Controller.Axis1.position())>=10)){
      Drive.stop(brake);
      printf("Driver PID move: cancelled by sticks or competition mode change.\n");
      return;
    }
    if(driverControl && driveTimer.time(msec)>=5000){
      Drive.stop(brake);
      printf("Driver PID move: timed out after 5 seconds.\n");
      Controller.rumble("---");
      return;
    }

    //Calculate how far the robot is from the target
    // Positive drive commands use reverse motor rotation.
    const double leftPosition = LeftBack.position(degrees);
    const double rightPosition = RightBack.position(degrees);
    if(!LeftBack.installed() || !RightBack.installed() ||
       !isfinite(leftPosition) || !isfinite(rightPosition)){
      Drive.stop(brake);
      printf("Drive PID: back motor encoder feedback became unavailable or invalid.\n");
      Controller.rumble("---");
      return;
    }
    const double averagePosition = (leftPosition+rightPosition)/2.0;
    double measuredValue = -averagePosition/360 *
        WHEEL_CIRCUMFERENCE/GEAR_RATIO;
    error=target-measuredValue;
    if(fabs(error)<=tolerance){
      break;
    }
    //Find integral value
    integral+= error*15/1000;
    //Prevent integral windup by capping the maximum integral value
    if (integral>maxIntegral){
      integral=maxIntegral;
    }
    if(integral<-maxIntegral){
      integral=-maxIntegral;
    }
    //Find derivative value
    derivative=(error-lastError)/0.015;
    lastError=error;
    //Calculate the target speed for the drivetrain
    total=kP*error+kD*derivative+kI*integral;
    //Spin drivetrain at the target speed
    
    Drive.spin(reverse,total,percent);
    


    //Short wait to save resources
    wait(15, msec);
  }
  //Brake motors after driving is finished
  Drive.stop(brake);
  //Short delay to come to a full stop
  wait(50, msec);
}
void turnPID(double target, double maxIntegral, double tolerance, double timeoutMs){
  if(!isfinite(target) || !isfinite(maxIntegral) || maxIntegral<0 ||
     !isfinite(tolerance) || tolerance<=0){
    Drive.stop(brake);
    printf("Turn PID: target must be finite, integral cap nonnegative, and tolerance positive.\n");
    Controller.rumble("---");
    return;
  }
  if(!isfinite(timeoutMs) || timeoutMs<0){
    Drive.stop(brake);
    printf("Turn PID: timeout must be finite and nonnegative.\n");
    Controller.rumble("---");
    return;
  }
  if(!inertialSensor.installed() || inertialSensor.isCalibrating()){
    Drive.stop(brake);
    printf("Turn PID: inertial sensor is missing or still calibrating.\n");
    Controller.rumble("---");
    return;
  }
  
  double error = target;
  double integral = 0;
  double lastError = error;
  const double kP = 1.1;
  const double kI = 0.12;
  const double kD = 0.12;
  const double settleTimeMs = 150;
  const double settleSpeedDegreesPerSecond = 5;
  
  const bool timeoutEnabled = timeoutMs>0;
  timer turnTimer;
  inertialSensor.setRotation(0,degrees);
  turnTimer.reset();
  double previousTimeMs = 0;
  double settledSinceMs = -1;
  bool settled = false;
  bool sensorFault = false;
  while(true){
    if(!inertialSensor.installed() || inertialSensor.isCalibrating()){
      printf("Turn PID: inertial sensor became unavailable during the turn.\n");
      sensorFault = true;
      break;
    }
    const double measuredValue = inertialSensor.rotation();
    if(!isfinite(measuredValue)){
      printf("Turn PID: non-finite inertial rotation during the turn.\n");
      sensorFault = true;
      break;
    }
    const double elapsedMs = turnTimer.time(msec);
    const double dt = (elapsedMs-previousTimeMs)/1000.0;
    error=target-measuredValue;
    const double derivative = dt>0 ? (error-lastError)/dt : 0;
    const bool withinTolerance = fabs(error)<=tolerance;
    if(withinTolerance && fabs(derivative)<=settleSpeedDegreesPerSecond){
      if(settledSinceMs<0){
        settledSinceMs = elapsedMs;
      }
      if(elapsedMs-settledSinceMs>=settleTimeMs){
        settled = true;
        break;
      }
    } else {
      settledSinceMs = -1;
    }
    if(timeoutEnabled && elapsedMs>=timeoutMs){
      break;
    }
    if(withinTolerance){
      integral = 0;
      Drive.stop(brake);
    } else {
      if((error>0 && lastError<0) || (error<0 && lastError>0)){
        integral = 0;
      }
      const double candidateIntegral =
          fmax(-maxIntegral, fmin(maxIntegral, integral+error*dt));
      const double candidateOutput =
          kP*error+kD*derivative+kI*candidateIntegral;
      // Do not wind up the integral against an already saturated motor command.
      if(fabs(candidateOutput)<=100 || candidateOutput*error<0){
        integral = candidateIntegral;
      }
      const double total =
          fmax(-100, fmin(100, kP*error+kD*derivative+kI*integral));
      LeftDrive.spin(reverse,total,percent);
      RightDrive.spin(forward,total,percent);
    }
    lastError=error;
    previousTimeMs=elapsedMs;
    wait(timeoutEnabled ? fmax(0, fmin(15, timeoutMs-turnTimer.time(msec))) :
                          15, msec);
  }
  Drive.stop(brake);
  if(sensorFault){
    Controller.rumble("---");
  } else if(!settled){
    printf("Turn PID: timed out after %.2f ms; remaining error %.2f degrees; not settled.\n",
           turnTimer.time(msec), error);
    Controller.rumble("---");
  } else {
    printf("Turn PID: settled at %.2f degrees for target %.2f; error %.2f; elapsed %.2f ms.\n",
           target-error, target, error, turnTimer.time(msec));
  }
  wait(50, msec);
}
void armPID(double target, double maxIntegral, double tolerance){
  if(!isfinite(target) || !isfinite(maxIntegral) || maxIntegral<0 ||
     !isfinite(tolerance) || tolerance<=0){
    Arm.stop(brake);
    printf("Arm PID: target must be finite, integral cap nonnegative, and tolerance positive.\n");
    Controller.rumble("---");
    return;
  }
  if(!ArmLeft.installed() || !ArmRight.installed()){
    Arm.stop(brake);
    printf("Arm PID: both arm motors are required for position feedback.\n");
    Controller.rumble("---");
    return;
  }
  
  //Initialize remaining variables
  double error = target;

  double derivative = 0;
  double integral = 0;
  double lastError = error;
  double total = 0;

  double kP = 8.5;
  double kI = .01;
  double kD = 0.3;
  ArmLeft.setPosition(0,degrees);
  ArmRight.setPosition(0,degrees);
  //Main loop, when the robot is more than the desired distance from the target
  while(fabs(error)>tolerance){

    //Calculate how far the robot is from the target
    const double leftPosition = ArmLeft.position(degrees);
    const double rightPosition = ArmRight.position(degrees);
    if(!ArmLeft.installed() || !ArmRight.installed() ||
       !isfinite(leftPosition) || !isfinite(rightPosition)){
      Arm.stop(brake);
      printf("Arm PID: arm encoder feedback became unavailable or invalid.\n");
      Controller.rumble("---");
      return;
    }
    const double measuredValue = (leftPosition+rightPosition)/2.0;
    error=target-measuredValue;
    if(fabs(error)<=tolerance){
      break;
    }
    //Find integral value
    integral+= error*15/1000;
    //Prevent integral windup by capping the maximum integral value
    if (integral>maxIntegral){
      integral=maxIntegral;
    }
    if(integral<-maxIntegral){
      integral=-maxIntegral;
    }
    //Find derivative value
    derivative=(error-lastError)/0.015;
    lastError=error;
    total=fmax(-100, fmin(100, kP*error+kD*derivative+kI*integral));
    
    Arm.spin(forward,total,percent);
    
    


    //Short wait to save resources
    wait(15, msec);
  }
  //Brake motors after driving is finished
  Arm.stop(brake);
  
  //Short delay to come to a full stop
  wait(50, msec);
}
/// how PID works:
//PID is a control loop feedback mechanism that calculates an error value as the difference between a desired setpoint and a measured process variable. It uses three terms to adjust the output: Proportional (P), Integral (I), and Derivative (D).
// Proportional: The proportional term produces an output value that is proportional to the current error value. It is calculated by multiplying the error by a constant (kP). A larger kP will result in a larger output for a given error, which can help the system respond more quickly to changes, but can also lead to overshooting the target if too high.
// Integral: The integral term accounts for the accumulation of past errors. It is calculated by summing the error over time and multiplying it by a constant (kI). This term helps eliminate steady-state error, but can also lead to overshooting if too high.
// Derivative: The derivative term predicts future error based on the rate of change of the error. It is calculated by taking the difference between the current error and the previous error, divided by the time interval, and multiplying it by a constant (kD). This term helps reduce overshooting, but can also introduce noise if too high.