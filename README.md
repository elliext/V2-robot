# 59975X V2 Robot

The V2 robot code for **Team 59975X**, competing in the **VEX V5 Robotics
Competition (V5RC)**.

This private repository contains the C++ VEX V5 project for the team's second
robot.

**`main` is production-only.** Test files, test build targets, and hardware-test
modes belong on the remote [test branch](https://github.com/elliext/V2-robot/tree/test).
The normal program can power motors after pre-auton confirmation. Hardware-test
defines are rejected on `main`; run host tests on `test`, not on `main`.

## V2 Robot Hardware

### Four-Motor Drivetrain

The V2 robot uses **four drivetrain motors** for navigation:

- **Left side:** two motors, on Brain ports **14** (front) and **20** (back).
- **Right side:** two motors.

The left and right sides provide forward/reverse movement and turning through
differential drive. Device configuration and drive-control code must use this
four-motor layout.

Manual driving uses a signed-square response on Axis 3 (forward/backward) and
Axis 1 (steering), after the existing 5-unit deadband:
`input * abs(input) / 100`. Inputs of 20, 50, and 100 become 4, 25, and 100;
negative inputs retain their direction. Small inputs are gentler without
reducing full-stick input.

Manual driver steering (controller Axis 1) is then scaled to 50% before the drive
mixer, making left/right turns slower. The B-button precision-mode scales,
autonomous PID, and vision-assisted steering are unchanged.
The curve is in `curveDriverInput()` and only applies to manual stick driving.
Adjust `kDriverSteeringScale` near the top of
[src/driver/Drivetrain.cpp](src/driver/Drivetrain.cpp): lower values slow manual turning,
and higher values increase it (use values from 0 to 1).

### Motor-Encoder Odometry (Opt-In)

[src/shared/EncoderOdom.cpp](src/shared/EncoderOdom.cpp) and
[include/shared/EncoderOdom.h](include/shared/EncoderOdom.h) estimate field position using
the left/right front motor encoders and the existing inertial sensor. No
tracking wheels are required. This module is not automatically started and
does not command motors or change autonomous paths.

Coordinates are inches: positive `x` is field-right, positive `y` is
field-forward, and heading is clockwise from field-forward. Heading accumulates
past 360 degrees. `reset(x, y, headingDegrees)` captures current sensor readings
and assigns the starting pose without resetting any hardware. Call it once
after inertial calibration, then call `update()` every 10–20 ms:

```cpp
#include "EncoderOdom.h"

EncoderOdom odom;

// Run after calibration, with the robot at the specified starting pose.
if (odom.reset(0, 0, 0)) {
  while (odom.update()) {
    const EncoderPose pose = odom.getPose();
    printf("Odom: x=%.2f y=%.2f heading=%.2f\n",
           pose.x, pose.y, pose.headingDegrees);
    wait(20, msec);
  }
}
```

Use a single task for all calls on an instance; the example is a standalone
monitoring loop, not a replacement for competition startup. Do not put it before
competition callback registration. Missing/disconnected motors, an unavailable
or calibrating inertial sensor, and invalid sensor values report errors and
return `false`. A sensor fault requires a new `reset()`; the last pose is retained
but is stale until tracking resumes.

The initial wheel diameter (3.25 inches), motor revolutions per wheel revolution
(5/3), and negative motor-forward signs match the current PID/drive convention.
Verify these constants against the physical drivetrain. The average left/right
travel estimates center motion; midpoint heading and arc correction account
for turns. It assumes the robot does not slide sideways.

Odometry uses the front encoders; distance PID preserves all hardware encoders.
The inertial `heading()` reading is independent of the `rotation()` reading
reset by `turnPID()`. Do not reset front motor positions, change inertial heading,
or recalibrate while tracking; reinitialize at a known pose afterward. Update
often enough that heading changes by less than 180 degrees between samples.
Drive-wheel slip and sideways pushes still cause unmeasured position error.

On the `test` branch, `make test` includes motor-free host tests for distance conversion, forward and
reverse movement, starting poses, turns/arcs, heading wraparound, and faults.

### Claw

The claw motor is connected to Brain port **11**. **R1** opens the claw and
**R2** closes it. Port 11 is separate from both left drivetrain motor ports.

Right Wing releases the claw at 300 rpm for 300 ms in a separate VEX task while
the following 40-inch `drivePID()` move runs. The timed `spinFor()` overload
does not accept `waitForCompletion`; putting it in the task preserves the
millisecond duration without blocking the autonomous sequence. Rotation-based
arm `spinFor(..., false)` calls remain unchanged.

### Toggle Mechanisms

The V2 design includes two toggle mechanisms:

| Mechanism | Location | Details |
|---|---|---|
| Back toggle | Rear of the robot | The robot retains a back toggle. Its actuation and controls still need to be documented. |
| Motor-controlled side toggle | Left side of the robot | An additional toggle operated by a motor, separate from the drivetrain motors. |

The remaining motor ports, drivetrain gearing, wheel dimensions, toggle travel
limits, and controller bindings still need verification. Confirm these details against
the physical robot before implementing device configuration and mechanism
controls.

## Current Status

### Auton Selector: Initial Match Configuration

At program startup, the Brain shows a pre-autonomous selection menu **before
inertial calibration**. Tap **Left Wing** or **Right Wing**, tap **Red** or
**Blue** for the optical-toggle target color, then tap **Confirm**. This does not
choose a sensor port: both optical-controlled toggle mechanisms use the selected
color. The touchscreen works without controller button input, including while
field control disables controller inputs.

You can also select on the controller:

- **Up:** select **Red** alliance; **Down:** select **Blue** alliance.
- **A:** confirm. Controller line 3 shows the wing name and alliance,
  for example `Right Wing Red`, then `Set Left Wing Blue` after confirmation.
- **Left directional arrow:** select **Left Wing**.
- **Right directional arrow:** select **Right Wing**.
  Holding an arrow does not cause repeated redraws; pressing both keeps the
  current wing unchanged.
- **L1/R1:** unused during selection.

Release **A** or any held touchscreen press after launching the program, then
press/tap again to confirm.
Selection redraws are batched and padded instead of clearing the line.
Console messages beginning with `Auton selector:` report initial selection,
changes, and confirmation to help diagnose controller input.
The AI Vision display is paused while this menu is open so it cannot erase the
buttons. Optical readings are hidden during selection. Vision display resumes after
pre-autonomous initialization while disabled. Inertial calibration has a 5-second limit and
reports an error if still calibrating; turns remain unavailable until calibration
finishes.
The controller rumbles two short pulses followed by one long pulse when IMU
calibration completes successfully during pre-auton. A missing/disconnected IMU
or calibration timeout produces three long error pulses instead, with no ready rumble.
After selection confirmation, pre-auton zeros all four drivetrain motor encoder
positions without moving the motors. This runs once at program startup, not at
every autonomous enable.

The initial configuration is Right Wing, Red. The selected `selectedWing` and
`redAlliance` settings in [include/autonomous/auton-selector.h](include/autonomous/auton-selector.h)
are available to autonomous and driver-control code. `selectedWing` uses the
`AutonWing::Right` and `AutonWing::Left` enum values, not numeric selections.
`selectAuton()` in [src/autonomous/auton-selector.cpp](src/autonomous/auton-selector.cpp) is called
from the VEX template's `pre_auton()` startup function, not from either
competition-phase callback. Restart the program to configure the next match.
This is manual pre-match configuration,
not automatic sensor-based detection.

For selection-only hardware testing, connect a powered Brain and controller.
Startup reports a missing inertial sensor and skips calibration; neither the
inertial nor AI Vision sensor is required to select the alliance and wing.
Autonomous turns still require the inertial sensor on port 1. Disconnect motor
Smart Cables for this test: existing startup powers the claw after confirmation
and calibration.
A one-off download to slot 4 can be used without changing the normal slot 1
project setting.

Any isolated motor-free selection program must be implemented on `test`, with a
separate output directory and an explicitly approved spare Brain slot.

**Right Wing** always calls `rightWing()` and **Left Wing** always calls
`leftWing()` in [src/autonomous/autonomos.cpp](src/autonomous/autonomos.cpp). Left Wing first calls
`activeToggle(Competition, redAlliance, ToggleSide::Left)` to operate only the
left toggle with the selected alliance color and returns if it fails. The right
toggle stays stopped, and its optical sensor is not required.
On success, it calls `testTurnPid(30, 0.02, 0.1)`. Right Wing calls
`testTurnPid(-45, 0.02, 0.01)` without operating the toggle.
Normal startup confirms alliance and wing before registering motor-control
competition callbacks, so the path cannot start with an unconfirmed selection.
Alliance color selects the toggle target; it does not mirror the turns.
Both functions are declared in
[include/autonomous/autonomos.h](include/autonomous/autonomos.h) and can also be called directly
from an autonomous case. The separate scoring helpers remain available but are
not currently called by either wing. Verify the routes on the physical
field before competition.

On `test`, `make test` also runs [AutonTest.cpp](https://github.com/elliext/V2-robot/blob/test/tests/AutonTest.cpp) against the
actual selector and autonomous code with fake controller/touchscreen inputs and motors.
It checks both alliances, ignored shoulder buttons, Right Wing / Left Wing
mapping, direct arrow selection, held/simultaneous-button behavior,
wing-name confirmation text, held-touch rejection, both direct scoring- and
wing-function calls and wing dispatch, current turn/drive/arm commands,
alliance forwarding to the active toggle, and stopping routes on toggle failure.
These host tests do not
verify physical field geometry or download anything to the robot.

### AI Vision Sensor: Detection and Approximate Distance Display

The AI Vision Sensor is configured on **Brain Smart Port 6**. Connect it to the
Brain with a Smart Cable, and connect the Brain to the computer by USB to
download the program. Direct sensor-to-computer USB is not needed for runtime
detection.

This display enables **pre-trained AI model detection and AprilTag detection**
(color detection stays off). It shows detected class names, IDs, confidence
scores, and center coordinates on the Brain screen after pre-autonomous setup
while disabled. Driver and autonomous modes use the telemetry screens described
under [Competition Telemetry and IRA PID Comparison](#competition-telemetry-and-ira-pid-comparison).
See [AprilTag Goal Detection](#apriltag-goal-detection)
for the tag line.
It does not steer, approach objects, change autonomous paths, or assign an
assist button. Existing controller optical readouts and driver controls remain
unchanged; **L1 already controls the arm**.

In [src/shared/AIVision.cpp](src/shared/AIVision.cpp):

- `kTargetClassName` is empty by default, so all detected model classes appear.
  Set it to an exact reported class name to filter the display.
- `kRefreshIntervalMs` controls the display/snapshot interval (default 250 ms).
- Up to 24 detections are sampled, with up to 3 matching objects displayed.
  Each object has two rows so class, ID, score, and center coordinates remain
  visible alongside bounding-box size and approximate distance.

The sensor can recognize only classes in its installed model. Hardware testing
with the Override model confirmed `Cup` (ID 4) and `RedYellowPin` (ID 2), and
confirmed that detections clear when the objects leave the view. Other pin
classes and goals have not yet been verified. No class names or IDs are
hard-coded as detection filters. Distance estimation supports `Cup` and any class
whose name ends in `Pin`; only `RedYellowPin` has been confirmed on hardware. Missing hardware and invalid
snapshot counts are reported on the Brain screen and in console output.
Detection resumes automatically after a detected disconnection and reconnection.

To check recognition, power on the Brain, download/run the program, and place
each desired game object in view. The Brain should show its class and position
if supported. This display adds no motor commands, but the **existing robot
program is not a motor-free test**: pre-autonomous setup and enabled competition
tasks retain their existing behavior. Keep the robot supported and mechanisms
clear while testing. Autonomous integration is deferred until recognition is
confirmed; driver aim-and-approach is described under
[Driver Aim and Approach Assist](#driver-aim-and-approach-assist).

#### AprilTag Goal Detection

[src/shared/AprilTag.cpp](src/shared/AprilTag.cpp) identifies goals from their AprilTags
using the field facts in [knowledge/field-setup.md](knowledge/field-setup.md):

| Tag | Goal |
|---|---|
| 0 | Center |
| 1 | Neutral |
| 2 | Alliance |
| 3 | Alliance |
| 4 | Neutral |

It is not confirmed whether Blue's tags are 1-4 or 5-8, so IDs 1-8 are accepted
and classified by `tagId % 4` (remainder 0 is tag 4). Other IDs are ignored.
Hardware testing detected tags 0-8 and displayed them as expected.
`detectGoalTags()` takes a tag snapshot, ignores unknown IDs and missing or
non-tag objects, and returns each tag's ID, role (center, alliance or neutral),
center, and size. The tag does not name a quadrant. It overwrites
`AIVision.objects`, so the display reads model objects first. Autonomous code
does not use it yet.

Footer line of the display: `Tags 3: 0=C 1=N 2=A` (tag ID, then `C` center,
`A` alliance or `N` neutral), `Tags: none`, or `Tags: snapshot error`. It
replaces the earlier tilt/occlusion note. Tilt and occlusion still make the
Cup/pin distance approximate.

#### Distance Calibration (Display Only)

The known cup height is **164.5 mm** and the pin length is **165.1 mm**.
The display uses the larger of bounding-box width and height as apparent length:

```text
focal length (pixels) = calibration length (pixels) * known distance (mm)
                       / known object length (mm)
distance (mm) = known object length (mm) * focal length (pixels)
                / apparent length (pixels)
```

After an explicitly requested download/run, calibrate using the Brain screen:

1. Place exactly one supported cup or pin upright, fully visible, near the
   image center at **812.8 mm (32 inches)** from the camera lens. Measure to the object
   center plane, not the robot bumper, and keep its long axis parallel to the
   image plane. Ensure the object does not touch any image edge.
2. Tap **Cal 812.8mm** on the Brain screen. The status must show `Cal OK`.
3. Move the object to measured distances and compare the displayed estimate.
   Supported detections show pixel dimensions and approximate millimeters.

Change `kCalibrationDistanceMm` in [src/shared/AIVision.cpp](src/shared/AIVision.cpp) if a
different reference distance is needed; the button and instructions follow it.
Calibration is held in memory only: restart or detected sensor
disconnection requires recalibration. A held touch calibrates only once;
release and tap again to recalibrate. Failed calibration does not overwrite
a previously valid reference. Missing/ambiguous supported objects and invalid
or edge-touching boxes are reported explicitly. A snapshot error cancels a
pending calibration tap.

Distances show `N/A` before calibration, for unsupported classes, or for invalid
or edge-touching boxes. Other pin classes need their exact reported names
verified before adding their known lengths.

These are **approximate camera-axis distances**, not ground-plane distances,
bumper clearances, or guaranteed measurements. Fully visible upright or
sideways objects aligned with an image axis work best. Diagonal orientation,
3D tilt, lying objects viewed from above, occlusion, detection-box jitter,
and the cup's transparent half can bias the box and therefore the estimate.
Bounding boxes alone cannot identify or correct those effects. No physical
accuracy has been established; verify at several measured distances and poses
before considering any future motion integration.

This feature issues no motor commands and changes no controller bindings.
The existing competition program still has motor initialization and controls;
calibration does not make that program safe for unsupported hardware testing.

Normal VS Code build/download uses `build/` and slot 1. Production vision refresh
is 250 ms and calibration is manual. Motor-free vision programs and automatic
calibration experiments must be developed on `test`, not added to `main`.
Use a separate output directory and an explicitly approved spare Brain slot.
The controller receives no separate robot program: the program runs on the Brain.

#### Driver Aim and Approach Assist

In driver control, the **Up** and **Down** buttons aim at and approach a target:

- **Up** (cup): hold to turn toward an *upright* cup (taller than wide). A cup that
  already holds a pin is preferred; otherwise the nearest (lowest in the image).
  A pin counts as in a cup when its center is within the cup's width and the boxes
  overlap vertically. Tipped cups and loose pins are ignored.
- **Down** (goal): hold to turn toward the nearest goal, judged by the largest
  AprilTag.
- **Search:** if nothing is in view after 0.4 s of holding, the robot sweeps in small
  left/right turn pulses with pauses (so the sensor gets steady frames), starting
  toward the side the target was last seen, and stops as soon as it sees one.
  The pulse size and speed are `kSearch*` in [src/driver/AutoAim.cpp](src/driver/AutoAim.cpp).
  Controller line 3 shows the live status (`Cup ok e+12 s64`, `Cup searching...`,
  `Cup NOT FOUND`) and why an approach ended.
- **Release** to drive up to the target. The controller rumbles once when the aim
  locks and twice on arrival; three long pulses mean no target, a lost target, or
  a timeout. A target that vanishes after reaching 80% of the stop size counts as
  arrived, since the sensor loses objects that are very close. Pushing either stick
  past 50% during the approach cancels it, and
  pressing a button again re-aims. Pressing both buttons cancels.

The sticks and the assist never drive together: [src/driver/AutoAim.cpp](src/driver/AutoAim.cpp)
holds the hardware-free state machine, and [src/driver/AssistDrive.cpp](src/driver/AssistDrive.cpp)
runs from `drivetrainTask`, which skips the stick drive while the assist is active.
Snapshots are taken under `AIVisionLock` so the assist and the Brain display do not
overwrite each other's `AIVision.objects`.

The aim point (`kAimCenterX`), stop sizes (`kCupStopSize`, `kGoalStopSize`), gains,
and speeds at the top of [src/driver/AutoAim.cpp](src/driver/AutoAim.cpp) are **untuned
estimates**. Tune them on the robot; each arrival prints the target size.
Only aiming and approaching are included; picking up and dropping stay manual.

Motor-free aim diagnostics must be developed on `test`, with a separate output
directory and an approved spare Brain slot. They are not part of `main`.

#### AI Vision Unit Tests

Run the host-side tests on the remote `test` branch without connecting any VEX
hardware, preferably using a separate worktree:

```sh
git worktree add ../V2-robot-test test
cd ../V2-robot-test
make test
```

This requires a host C++11 compiler (`c++` by default; override with
`HOST_CXX=clang++` if needed), but no VEX SDK or additional test dependencies.
The tests compile the actual [AI Vision display code](src/shared/AIVision.cpp) against
small sensor, timer, and screen fakes on [test](https://github.com/elliext/V2-robot/blob/test/tests/fakes/vex.h).
Each case runs in a separate process so the display's static state is isolated.

The 28 cases cover missing hardware, model and tag configuration, reported object
data, default all-class filtering, rejected object types/nonexistent objects,
stale-data clearing, the 3-object/two-row display limit with 24 detections,
invalid snapshot counts and recovery, the exact 250 ms refresh boundary,
and reconnection. Distance cases check exact reference/scaled output, sideways
boxes, cup versus pin dimensions, invalid/clipped boxes, calibration ambiguity,
touch debouncing and taps between snapshots, disconnect invalidation, and
snapshot-fault cancellation. Nine AprilTag cases cover the tag table, geometry, filtering, output limits, snapshot errors, and the combined
model-and-tag display.
The same cases also run with `AI_VISION_TEST` and its exact 1000 ms refresh
boundary, plus three auto-calibration cases covering the five-sample threshold,
pin exclusion, averaging, instability/progress resets, and one-shot behavior.
The test binary is stored under `build/tests`, separately from the robot build.

These AI Vision tests live on `test`, not `main`. They do not download
or run anything on the Brain, test motor movement, validate a real AI model, or
prove physical recognition. The earlier Cup and RedYellowPin results above are
hardware observations; real-world recognition still requires a hardware test.

Keep object-detection test photographs outside this repository. They are local
test data, not required by `make test`; `/rypc.png` is ignored to prevent
accidental inclusion in future commits.

The source files, headers, and build files were copied from the team's
`for_now_use_this` project. They include device definitions, pre-autonomous
initialization, match setup and autonomous paths, PID movement, and separate
driver-control tasks for the drivetrain, arm, claw, and toggle.

**Hardware adaptation is in progress.** The code now configures four drivetrain
motors (two per side), the arm and claw, and two toggle motors. The left drivetrain
and claw ports have been corrected to match the confirmed wiring. The left toggle
motor is on port 13 and the right toggle motor is on port 3. Verify all remaining device ports, motor cartridges,
gearing, controls, and autonomous movements before downloading or running this
code on V2.

V2's own README and VS Code project settings are retained.

## Toggle Driver Control

- **Hold Button X:** run both toggle motors in reverse at
  100% power.
- **Hold Button A:** use the optical sensors to turn each toggle to the selected
  alliance color. Each side runs at 100% until its own sensor sees a nearby
  object of the target color, and stays stopped after reaching the target until
  A is released. This is nonblocking and remains active only while A is held;
  unlike autonomous, there is no automatic 2-second timeout.
- **Release both A and X:** stop powering both motors with **coast**, without
  active braking or position holding. The mechanism can continue moving from
  momentum. Releasing A cancels optical control; press it again to start fresh.
- **A and X together:** X manual control takes priority. Releasing X while A is
  still held starts a fresh optical-control session.
- Sensor failure stops both motors in optical mode and reports the error once
  per hold. Release A before retrying. Driver-control exit also coasts the motors.

The passive-toggle optical-sensor example remains commented out and inactive.
Driver Button X control remains manual and does not use the optical sensors.
Button A no longer activates the arm's -30/+30-degree preset; the arm's existing
manual controls and position holding remain in place. A still confirms the
match configuration during initial setup.

## Optical Sensor Controller Display

Only while driver control is enabled and **Button A is held**, controller lines
1 and 2 and the Brain show live readings for the left (port 10) and right
(port 15) optical sensors:

```text
L H: 25 Y Near:Y
R H:220 B Near:N
```

`H` is the hue in degrees; `Near:Y` means the sensor detects a nearby object,
and `Near:N` means it does not. A disconnected sensor shows `sensor missing`
instead of a numeric reading. Hue is most useful when an object is nearby.

Readings refresh approximately every 100 ms while A is held in enabled driver
control. Releasing A or disabling clears the optical readings. Pressing A again
forces a redraw, even if sensor values have not changed. Startup selection,
disabled mode, and autonomous do not display optical readings, so autonomous
PID messages are not overwritten. Optical output does not use controller line 3.
The display only reads sensors; Button A's existing active-toggle motor control
is unchanged and still runs while A is held.

Optical lines are written only when their displayed text changes, without
clearing first. Disconnected sensors still show `sensor missing`, but the same
message is not repeatedly cleared and rewritten.

On `test`, `make test` includes [OpticalDisplayTest.cpp](https://github.com/elliext/V2-robot/blob/test/tests/OpticalDisplayTest.cpp)
to check change-only rendering, the 100 ms refresh boundary, reconnection,
preservation of selection line 3, and the absence of display-driven motor commands.
Selector tests also cover release-before-confirm and batched, non-clearing redraws.

## Active Toggle Autonomous Helper

- **Left optical sensor (`toggleOpticalLeft`):** Brain port **15**, controls the left toggle motor on
  port **13**.
- **Right optical sensor (`toggleOpticalRight`):** Brain port **5**, controls the right toggle motor on
  port **3**.
- During initial match setup, use **Up** to select **Red**, or **Down**
  to select **Blue**, then **A** to confirm.
  The controller displays the wing name and alliance. The default color is Red.
  Color selection affects the active toggle only; it does not mirror existing
  autonomous routes.
- **Left Wing** calls the left-only active toggle at the beginning of the route
  and only turns if the left sensor confirms the selected color. The right
  toggle stays stopped. **Right Wing** does not call it. To use both toggles in another autonomous sequence, position
  the robot at the toggles, stop the drivetrain, and call `activeToggle()`.
- Each toggle runs independently in reverse at **100%** until its sensor
  detects a nearby object of the selected color. It keeps turning when no object
  is detected; the autonomous timeout or releasing the driver button stops it.
- When a side first detects the selected color nearby, it keeps spinning for
  **30 ms**, then brakes instead of coasting. It confirms the color for another
  **100 ms** before reporting success (at least 130 ms total continuous detection).
  Losing the color or proximity resets this sequence. The autonomous and driver
  toggle loops run every 10 ms; timing is approximate and subject to scheduling.
  Both sides are checked throughout the action: a side resumes turning if the
  color or proximity is lost, even after it was previously confirmed. Autonomous
  succeeds only when both sides are currently confirmed, and leaves both motors
  braked. Driver **A** keeps checking and correcting until released.
- The temporary timeout is **2 seconds**. Timeout, a missing/disconnected sensor,
  or leaving autonomous stops motor power; failures print a message and rumble
  the controller. Sensor lights remain on after a toggle session so the
  controller readings use the same lighting as the color checks.

The implementation uses sensor lights at 100%, an object-detection threshold of
40, red hue at most 24 or at least 360, blue hue from 100 through 350, and yellow
hue from 24 through 70. The display labels these colors R, B, Y, or ?.
Verify detection under competition lighting
and tune the hue thresholds and `TIMEOUT_MS` in [src/shared/Toggle.cpp](src/shared/Toggle.cpp)
on the robot. Braking reduces overshoot but must still be checked on the robot;
test the 100% setting and `kTargetStableMs` carefully. Both independent wing
paths remain separate; only Left Wing invokes the active toggle before turning.
Its left-only call retains the same 30 ms overrun, 100 ms color confirmation, 2-second timeout,
braking, and error handling; a missing right optical sensor does not block it.

### Calling the Active Toggle from an Autonomous Sequence

With [include/autonomous/autonomos.h](include/autonomous/autonomos.h) included, call:

```cpp
if(!activeToggle()){
  return;
}
```

The no-argument function uses the selected Red/Blue alliance color and the
current competition state. It blocks until both toggles reach the target color
or the 2-second timeout ends. It returns `true` on success and `false` on a
timeout, sensor failure, or an invalid/ended autonomous mode, so the sequence can
avoid continuing after a failure. Position the robot at the toggles and stop
drivetrain motion before calling it.

To operate only the left toggle, use
`activeToggle(Competition, redAlliance, ToggleSide::Left)` from
[include/shared/Toggle.h](include/shared/Toggle.h). Use `ToggleSide::Right` for right-only.
The optional side argument defaults to `ToggleSide::Both`, so existing
two-argument and no-argument calls still operate both toggles.

## Getting Started

1. Clone this repository:
   ```sh
   git clone https://github.com/elliext/V2-robot.git
   ```
2. Open the `V2-robot` folder in Visual Studio Code with the VEX Robotics
   extension installed.
3. Install the VEX V5 C++ toolchain and the project SDK,
   `V5_20240802_15_00_00`, through the extension.
4. Adapt the copied device configuration, autonomous paths, and driver
   controls to the V2 hardware described above.
5. Build the project, connect the V5 Brain, and download the program using the
   VEX extension. The project is currently configured for program slot **1**.

Repository access is required to clone this private project. Collaborators must
accept their GitHub invitation first.

### Download Checklist

1. Open this project's `V2-robot` folder in VS Code, not the original
   `for_now_use_this` folder, and select V2 as the active VEX project.
2. Install the recommended **VEX Robotics** and **C/C++** extensions. Ensure the
   VEX extension has installed the V5 C++ toolchain and the SDK version listed
   above.
3. Use the VEX extension to build the project. A successful build produces
   `build/V2-robot.bin`, the program binary to download.
4. Power on the V5 Brain and connect it to the computer using a USB data cable.
   Confirm that the VEX extension detects and selects the intended Brain.
5. Confirm the destination program slot. This project's default is **slot 1**;
   downloading there replaces any program already in that slot.
   Use **slot 4** only as a temporary local override for vision-related testing.
   Restore slot 1 afterward; do not commit or push the temporary slot-4 override.
6. Use the VEX extension's download action. If the Brain is not detected, check
   its power, the USB data cable, and device selection before retrying.

The repository includes its source, headers, build rules, and VEX project
settings. The toolchain, SDK, and connected Brain are external requirements;
generated binaries are not committed to Git.

**Download readiness does not mean the code is ready to run on V2.** Adapt and
verify the hardware configuration first, and do not use a download-and-run
action before that verification.

## Project Structure

| Path | Purpose |
|---|---|
| [src/main.cpp](src/main.cpp) | Competition setup, pre-autonomous initialization, autonomous execution, and driver-control loop. |
| [src/robot-config.cpp](src/robot-config.cpp) | Device definitions and `vexcodeInit()`. |
| [include/robot-config.h](include/robot-config.h) | Device declarations shared by the robot code. |
| [include/vex.h](include/vex.h) | VEX SDK includes and common macros. |
| [src/driver/Drivetrain.cpp](src/driver/Drivetrain.cpp) and [src/autonomous/PID.cpp](src/autonomous/PID.cpp) | Joystick driving and PID-based movement. |
| [src/shared/functions.cpp](src/shared/functions.cpp) and [include/shared/functions.h](include/shared/functions.h) | Shared motor-degrees-to-inches conversion, drivetrain position, and thread-safe PID position offsets. |
| [src/autonomous/auton-selector.cpp](src/autonomous/auton-selector.cpp) and [include/autonomous/auton-selector.h](include/autonomous/auton-selector.h) | Initial alliance and wing selection; shared settings for autonomous and driver control. |
| [src/autonomous/autonomos.cpp](src/autonomous/autonomos.cpp) | Autonomous path using the selected match configuration. |
| [src/shared/AIVision.cpp](src/shared/AIVision.cpp) and [src/shared/AprilTag.cpp](src/shared/AprilTag.cpp) | AI Vision display and AprilTag goal identification. |
| [src/driver/Arm.cpp](src/driver/Arm.cpp), [src/driver/Claw.cpp](src/driver/Claw.cpp), and [src/shared/Toggle.cpp](src/shared/Toggle.cpp) | Original robot mechanism controls to adapt for V2. |
| [.vscode/](.vscode/) | VEX project settings and C++ editor configuration. |
| [makefile](makefile) and [vex/](vex/) | Build configuration and rules. |

Generated build outputs are excluded from Git.

## Development

### Source Folder Organization

Source folders use consistent lowercase names:

- `src/autonomous/`: autonomous routes, startup selection, and PID/curve moves.
- `src/driver/`: manual drivetrain and mechanism control, automatic arm lift,
  and driver vision assist.
- `src/shared/`: optical toggles, displays, vision/tag detection, odometry,
  and shared conversion helpers.
- `src/main.cpp` and `src/robot-config.cpp`: startup and hardware configuration.

Headers mirror these groups in `include/autonomous/`, `include/driver/`, and
`include/shared/`. The common `vex.h` and `robot-config.h` stay directly in
`include/`. Compiler include paths cover all three groups, so existing include
statements are unchanged. Keep header filenames unique across these folders.
The Makefile discovers sources and headers at the top level and one subfolder level.
Folders organize the code; they do not restrict calls between modes.

### Goal Hugging

[src/autonomous/Hugging.cpp](src/autonomous/Hugging.cpp) and [include/autonomous/Hugging.h](include/autonomous/Hugging.h)
provide an autonomous-only forward push with a gentle left/right wiggle.
The header is included in autonomous code, but no existing route calls it.
Position the front of the robot close to the goal before calling it:

```cpp
if (!hugging(2500, 20, 0.8, 20)) {
  return;
}
```

Parameters (all optional) are **timeout in milliseconds** (2500), **maximum
power** (20), **contact current per motor in amps** (0.8), and **maximum contact
motor-shaft speed in rpm** (20). Power is a voltage cap: 20 means at most 2.4 V
per side, not a velocity target. Each side varies between half and all of the
cap over a 400 ms wiggle cycle; neither side reverses.

After ignoring the first 300 ms of startup load, all four drivetrain motors must
simultaneously have current at or above the threshold and absolute speed at or
below the threshold for 400 ms continuously. Any loss of that condition resets
confirmation. A single current peak, only one loaded side, or wheels still
spinning does not count. Voltage is measured for diagnostics, not used as proof
of resistance. Minimum motor current, maximum absolute speed, and peak measured
voltage are printed to the console every 200 ms without replacing the controller
action list.

On contact the drivetrain brakes and logs `Hugging: contact` to the completed
action displays. Timeout, invalid inputs, missing/non-finite motor feedback, or
leaving enabled autonomous also brake, report the reason, and return `false`.
This function does not move the arm or claw and requires no inertial sensor.

**Contact is a heuristic, not verified goal alignment.** A jam or another
obstacle can also produce this condition, while spinning wheels may prevent
success even against a goal. There is no reliable automatic "best peak" from
voltage alone. Start with low power and a short timeout; observe free-driving
and seated current/speed readings on the real robot, then tune the thresholds.
The defaults are uncalibrated starting values and may time out. Do not lower
the current threshold below normal driving load or raise the speed threshold
enough to accept normal travel; if the readings overlap, use a physical contact
or distance sensor rather than relying on this heuristic.

Production compilation and isolated host checks cover the startup delay,
continuous contact confirmation and reset, forward-only alternating voltage
commands and caps, one-sided/spinning-wheel rejection, motor feedback faults,
timeouts, mode cancellation, invalid inputs, and success-only logging. These
checks do not establish physical contact-detection accuracy.

### Swing Turns

[src/autonomous/SwingTurn.cpp](src/autonomous/SwingTurn.cpp) adapts swing-side selection from
[RW-Template's MIT-licensed `swing()`](https://github.com/richardbwang/RW-Template/blob/c7e3f9962ce15858f0d8de81fe1890b7ba8b499c/src/motor-control.cpp).
The copyright/license notice is retained in the source.
[include/autonomous/SwingTurn.h](include/autonomous/SwingTurn.h) is included in autonomous code,
but existing routes are unchanged and do not call it automatically.

```cpp
if (!swing(45, 1, 4000, 30)) {
  return;
}
```

Parameters are **relative turn degrees**, **drive direction** (`1` forward,
`-1` backward), **timeout in milliseconds**, and **maximum power percent**
(optional, defaults to 40). Positive degrees mean clockwise. Angles are measured
from the heading at the start of each call, without resetting the IMU. Unlike
RW's original API, this adaptation does not take an absolute heading, voltage
limit, or `exit`/chaining flag; it always stops at the end.

| Call | Held/pivot side | Moving side initially |
| --- | --- | --- |
| `swing(45, 1, 4000, 30)` | Right | Left forward |
| `swing(-45, 1, 4000, 30)` | Left | Right forward |
| `swing(45, -1, 4000, 30)` | Left | Right backward |
| `swing(-45, -1, 4000, 30)` | Right | Left backward |

The moving side may reverse briefly to correct overshoot; the pivot side stays
held throughout. A swing moves the robot's center around the held wheel side,
not around the drivetrain center like a point turn. Allow extra clearance.

This blocking routine requires enabled autonomous, an installed/calibrated IMU,
and all four drive motors installed. It holds both sides after remaining within
2 degrees at no more than 5 degrees/second for 250 ms, then logs `Swing` in the
completed-action display. Invalid inputs, sensor faults, timeouts, or competition
mode changes brake both sides, print an error, rumble, and return `false`.

Start at a 30% cap and tune `swingKP` and `swingKD` near the top of
[src/autonomous/SwingTurn.cpp](src/autonomous/SwingTurn.cpp) on the robot. These are independent
starting gains, not certified values; no extra half-power scaling is applied.
Verify both turn signs and forward/backward approaches before using it near
field objects. Do not continue a sequence after it returns `false`.
Production compilation and isolated host simulation checks cover all four
turn/direction combinations, relative angles across 360 degrees, zero turns,
fixed pivot sides, power caps, hold stops, timeouts, mode cancellation, bad
sensor feedback, and input validation. These are logic checks, not physical
hardware tuning or accuracy guarantees.

### Robot-Relative Boomerang Curves

[src/autonomous/Boomerang.cpp](src/autonomous/Boomerang.cpp) adapts the MIT-licensed moving-carrot
geometry from [RW-Template's boomerang implementation](https://github.com/richardbwang/RW-Template/blob/c7e3f9962ce15858f0d8de81fe1890b7ba8b499c/src/motor-control.cpp).
The upstream copyright and license are retained in the source. This is a
standalone adaptation, not the entire RW motion library or a drop-in API.
It is available through [include/autonomous/Boomerang.h](include/autonomous/Boomerang.h), already
included in autonomous code. No existing route calls it automatically.

Example to add deliberately to a wing routine, with clear space around the robot:

```cpp
if (!boomerang(12, 24, 45, 6000, true, 0.4, 30)) {
  return;
}
```

| Argument | Meaning |
| --- | --- |
| `x`, `y` | Target inches right and ahead relative to the robot **at this call's start** |
| `headingDegrees` | Final robot heading relative to that same start; clockwise positive |
| `timeoutMs` | Maximum move duration, including settling, in milliseconds |
| `forwards` | `true` drives toward the carrot forward; `false` approaches in reverse |
| `lead` | Dimensionless carrot offset factor, 0 through 0.6; default 0.4 |
| `maxPower` | Final limit for each drive side, in percent; default 50 |

Each call creates its own odometry frame; consecutive targets are **not global
field coordinates**. It uses the existing front motor encoders and IMU through
`EncoderOdom`, validates all four drive motors, and does not reset hardware
encoders or the IMU. It must own the drivetrain exclusively during enabled
autonomous. Missing/invalid feedback, mode changes, and timeouts brake the drive,
report an error, and return `false`. Success requires position within 0.75 inches
and heading within 2 degrees for 250 ms, then holds the drivetrain and logs
`Boomerang: complete`. Do not continue a sequence after `false`.

Differences from RW: robot-relative coordinates, percent outputs, a 20 ms PD
loop, a final heading-alignment stage, and no global odometry task, motion
chaining, feedforward/slip model, or RW PID class. The 100 percent/second slew
limit and final power cap replace RW's voltage-based limits. There is **no
additional half-power multiplier**: a `maxPower` of 30 caps both sides at 30%.
The reported 13-inch track width is not required by this carrot/IMU odometry
method; it is not being silently used as a radius or calibration factor.

For consistency, tune on the physical robot in this order:

1. Verify wheel diameter and external gearing: currently 3.25 inches and
   5:3 motor-to-wheel revolutions in both `functions.cpp` and `EncoderOdom.cpp`.
   Measure several straight runs; forward travel must read positive on both sides.
2. Verify IMU calibration with the robot stationary and confirm clockwise turns
   read positive. Correct mechanical slip, wheel misalignment, loose gears, or
   motor reversals before tuning gains.
3. Begin with a low final power cap such as 30 and `lead = 0`. First try a straight
   target such as `(0, 24, 0)`, then an offset target such as `(12, 24, 45)`.
   Leave room for turns in place, including the final heading alignment.
4. Tune `distanceKP`, `distanceKD`, `headingKP`, and `headingKD` near the top of
   `Boomerang.cpp`. They are independent starting values, **not certified gains**
   or copies of `testPid()`'s gains. Increase P gradually; add D to reduce
   oscillation. These D terms use seconds, unlike RW's per-iteration derivative.
5. Increase lead toward 0.3-0.4 after basic position and heading control work.
   Repeat left and right targets, short and long moves, and reverse approaches
   before increasing power. Record actual endpoint position/heading over several
   runs on the same field tiles and with normal battery/load conditions.
6. Motor-encoder odometry cannot remove error from wheel slip or collisions.
   Consider tracking wheels if repeatability is insufficient; do not mask drift
   by making tolerance arbitrarily tight. Reset the physical starting pose
   consistently for every run. Do not copy simulator success as hardware proof.

Production builds verify compilation and linkage only. Hardware tuning and
repeatability checks are still required; isolated test code belongs on `test`.
An isolated host simulation using the production boomerang and odometry sources
also checks mirrored/reverse targets, heading wrap and relative frames, settling
tolerances, the final power cap, timeouts, mode cancellation, disconnected motors,
invalid feedback, and input validation. These are logic checks with an idealized
13-inch differential-drive model, not measured hardware performance.

### Drive PID Distance Feedback

`testPid(targetInches, timeSlice, tolerance, timeoutMs)` accepts an optional
fourth argument for its timeout in **milliseconds**, defaulting to **5000**.
The time slice remains in **seconds** and tolerance remains in **inches**:

```cpp
testPid(24, 0.02, 0.1, 3000);
```

This allows up to 3 seconds to reach the target. Timeout brakes the drivetrain,
shows `Drive: timed out` on the controller, reports the timeout to the console,
and returns `false` without logging a completed action. The loop sleep is capped
by the remaining timeout. Timeout values must be finite and greater than zero.
Successful moves retain their existing coast stop, gains, and heading correction.
Three-argument calls use the 5-second default. The Right Wing call explicitly
uses 3000 ms and continues to the next arm command when the move returns,
including on timeout. It does not branch on the return value, so other reported
PID failures also allow the route to continue. Callers that need to abort can
check the boolean result and return explicitly.

Include [include/shared/functions.h](include/shared/functions.h) to use
`degreesToInches(motorDegrees)` and `getCurrentPosition()`. Their implementations
live in [src/shared/functions.cpp](src/shared/functions.cpp), along with the software position
offset helpers used by PID moves. Both main and autonomous source files include
this header. `getCurrentPosition()` reports average drivetrain travel in inches
relative to the latest PID position reset; moving these helpers does not change
their conversion, encoder, or locking behavior.

During driver control, press **L1 + L2 together** with the drive sticks centered
to start one **24-inch forward PID move**. Both buttons must first be released
after entering driver control and between attempts. Releasing them after the
move starts does not cancel it. Moving Axis 1 or Axis 3 to magnitude 10 or more,
leaving enabled driver control, an encoder fault, or a 5-second timeout stops it.
Manual/vision drive commands cannot compete with the move; vision assist is
reset before it starts. Individual L1/L2 arm controls remain available, but
holding both buttons holds the arm instead of moving it.

`drivePID(targetInches, kP, kI, kD, timeoutMs)` accepts a fifth argument for
the timeout in **milliseconds**, defaulting to **5000**. For example:

```cpp
drivePID(40, 5, 0.0001, 0.2, 3000);
```

This allows up to 3 seconds for the move. Timeout applies in autonomous as
well as driver control: it brakes, reports `Drive: timed out` on the controller
and a console warning, and returns `false` without logging a completed action.
The control-loop wait is capped by the remaining timeout. Timeout values must
be finite and greater than zero. Calls without this argument now use the
5-second default instead of running indefinitely. Right Wing explicitly uses
5000 ms for its 40-inch and 8.5-inch drives and continues when either move
returns, including on timeout.

The optional sixth `drivePID` argument is a pointer to the competition object
for driver-only stick/mode cancellation. The driver shortcut passes
`drivePID(24, 6, 0.15, 0.05, 5000, &competitionState)`, preserving its 5-second
timeout and existing cancellation behavior.
On successful completion within 0.1 inches of the target, `drivePID` stops all
four drivetrain motors with hold braking to resist movement until another
drivetrain command takes over. Fault and cancellation stops still use brake mode.
Distance PID power is multiplied by 0.5 after the +/-100% clamp and before
heading correction. This applies to both autonomous and driver-triggered
distance PID moves; turn PID output is unchanged.
During autonomous, the controller shows the latest three completed actions,
such as `Drive PID: 14.0 in` and `Turn PID: 40.0 deg`. Normal PID distance,
gain, and turn-progress messages do not overwrite this list. It stays visible
after the routine finishes and while disabled, until a new auton run or another
controller status display replaces it. Sensor faults and turn timeouts still
report errors on line 2. Non-autonomous `testPid()` displays remain unchanged.
Optical readings only replace controller lines 1 and 2 while A is held in
enabled driver control; releasing A clears those optical lines.

`drivePID` uses 3.25-inch wheels and a 36-tooth motor gear driving a 60-tooth
wheel gear. Distance is motor revolutions times wheel circumference divided by
`5/3`, with no extra calibration factor. Because positive drive commands spin
the motors in reverse, the average of all four drivetrain encoder readings is
negated before this conversion so measured distance and target distance have
matching signs. Each move captures a software position offset instead of
resetting the hardware encoders, preserving continuous readings for odometry.
Missing/disconnected drive motors or invalid encoder readings stop the drive
and report an error. PID gains and turn control are unchanged.
Test a short move in both directions in open space before running autonomous.

### Competition Telemetry and IRA PID Comparison

Compared with the [IRA Summer Template](https://github.com/IRA-Programming/IRA-Summer-Template/tree/3cf08f5cd284824c53e2740bc3b58d3fbef62220),
V2 already includes the necessary drive/turn PID declarations, distance conversion,
motor-side commands, integral limits, output limits, and 20 ms control loops.
V2 retains its four-motor layout, reversed forward-drive convention, heading
correction, encoder-preserving software offset, sensor checks, and existing
gains. The template's six-motor configuration, hardware encoder resets, and
70% drive-output scaling are not imported.

The Brain display has one owner after pre-auton:
[src/shared/RobotDisplay.cpp](src/shared/RobotDisplay.cpp), called by the main loop every 100 ms.
It selects the screen from the enabled competition mode:

| Mode | Brain screen | Controller display |
| --- | --- | --- |
| Startup selection | Wing/alliance menu, unchanged | Wing and alliance; no optical readings |
| Disabled after setup | AI Vision before any auton run; completed-action list retained after auton until driver control starts | Last status/fault messages retained; no optical refresh |
| Enabled driver control, A released | Hold-A prompt | No optical readings; last status/fault messages retained unless clearing released optical lines; driver assist can update line 3 |
| Enabled driver control, A held | Left/right optical hue, color classification, brightness (%), nearby-object status, selected alliance; missing sensors are labeled | Optical readings on lines 1 and 2; driver assist can update line 3 |
| Enabled autonomous | Rolling list of completed PID moves and optical-toggle actions | Latest three completed actions; sensor faults replace line 2 |

The autonomous Brain screen lists the latest eight completed actions, for
example `Drive PID: 30.00 inches` and `Turn PID: 23.00 degrees`. These numbers
are the completed commands' targets, not live encoder measurements. Successful
optical-toggle actions are also listed. Failed moves and timed-out turns are
not listed as completed. The list resets at the start of each autonomous run,
draws immediately when an action completes, and refreshes every 100 ms through
the main display loop. It stays visible after the routine returns and while
disabled, instead of being replaced by AI Vision. Driver control ends this
retained view; a new auton run starts a fresh list. The controller also shows
the latest three actions immediately on completion, using `in` and `deg` to fit
its smaller screen. Movement behavior is unchanged.

The optical Brain screen adapts the template's driver hue/brightness display
to both V2 sensors, adding proximity and missing-sensor reporting. It does not
clear the screen after printing. Screens clear once on a mode change or optical
display toggle; values are padded in place on subsequent updates. Optical
readings are shown only while A is held in enabled driver control. The autonomous callback
clears old controller lines before starting the selected route.

The autonomous action list replaces the previous per-motor measurement screen.
Positive distance targets mean forward travel; positive turn targets mean
clockwise turns. The display does not reset encoders or command motors.

AI Vision's full-screen diagnostics and touch calibration are paused during
enabled driver/autonomous modes so they cannot erase telemetry. Vision-assisted
driving continues to use its own sensor snapshots; its control behavior is
unchanged. Calibrate the AI Vision display while disabled.

### Arm Position Holding

#### Automatic Lift While Backing Up (Pending Calibration)

[src/driver/AutoArmLift.cpp](src/driver/AutoArmLift.cpp) and
[include/driver/AutoArmLift.h](include/driver/AutoArmLift.h) provide `autoArmLift()`.
The driver arm controller calls it every 20 ms, so the function continuously
checks its own conditions without needing a separate task or blocking the drive.
It is **disabled until the lowered position and desired lift are supplied**.
Near the top of the source, set `kLoweredArmPositionDegrees` and `kLiftDegrees`
(a positive relative lift), then set `kAutoArmLiftEnabled` to `true`.

The trigger requires all of the following:

- Enabled driver control; autonomous routes are unchanged.
- Reverse stick below -5 and all four drive motors reporting more than 5 rpm
  in the backing-up direction. Pure turns, forward travel, and a stalled
  drivetrain do not qualify.
- Measured forward/closing claw motion above 5 rpm within the last **6000 ms**.
  Opening does not refresh this timer; a stalled claw does not refresh it either.
- Both arm encoders within `kLoweredToleranceDegrees` (initially 10 degrees)
  of the configured lowered position.
- No manual arm command (L1, L2, or B).

It starts one non-blocking relative lift per continuous backing episode, using
reverse arm rotation at 25% speed. The lowered-position test applies only when
starting the lift, not while the arm moves away from that position. Stopping
reverse travel, losing recent-closing eligibility, or a manual arm command
cancels the lift. The arm is held after completion/cancellation; manual input
takes over immediately. Driver idle holding captures the new position instead
of pulling the arm back down. A 1500 ms timeout or missing/invalid motor
feedback stops the automatic action and reports an error. Recency and trigger
state reset when driver control starts, so autonomous claw activity is not
carried into the feature.

The current driver arm controller uses independent P-only holding for `ArmLeft`
and `ArmRight` when no arm command is pressed. It does not expose an `armPID`
autonomous helper; the IRA template does not supply one either. The telemetry
change does not alter arm control.

### Turn PID Feedback

The current signature is `turnPID(targetAngle, kP, kI, kD)` with defaults
`0.5`, `0.005`, and `0.04`. All arguments after the angle are gains, not
integral caps, tolerances, or timeouts. For example, `turnPID(90)` uses the
defaults; `turnPID(90, 0.6, 0.005, 0.04)` overrides the proportional gain.
It brakes after reaching the existing 2-degree tolerance, caps the integral
at +/-100, and limits output to +/-100%. This helper has no settling interval
or timeout; these behaviors are unchanged by the display update.

`testTurnPid(targetAngle, timeSlice, tolerance)` is the separate existing turn
helper with a 5-second timeout and 300 ms settling requirement. Its arguments
are not interchangeable with those of `turnPID`.

Positive turn targets are clockwise (right); negative targets are
counterclockwise (left), matching the inertial sensor's signed rotation.
The inertial sensor is currently configured on Brain port **17** and must finish
calibrating while the robot is stationary. Turns are rejected if the sensor
is missing or still calibrating.

- Keep motor ports, gear cartridges, and reversal settings consistent with the
  physical V2 robot.
- Verify the two drive motors per side and the left/right toggle motor and sensor
  pairings against the physical robot. Confirm the back toggle's actuation.
- Establish safe travel limits and stopping behavior for the motor-controlled
  side toggle before testing it.
- Document driver controls and autonomous paths here as they are implemented.
- Build and test changes on the robot before using them in competition.
