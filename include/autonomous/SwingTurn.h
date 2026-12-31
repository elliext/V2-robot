#pragma once

// Relative degrees: positive clockwise, negative counterclockwise.
// driveDirection must be 1 (forward swing) or -1 (backward swing).
// Blocking, enabled-autonomous only; maxPower is percent, not RW voltage.
// Holds on success; brakes and returns false on failure or cancellation.
bool swing(double angleDegrees, int driveDirection, double timeoutMs,
           double maxPower = 40);
