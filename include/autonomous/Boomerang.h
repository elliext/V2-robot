#pragma once

// Blocking autonomous-only move. Each call starts at (0,0,0):
// x is inches right, y is inches ahead, heading is degrees clockwise.
// maxPower is a final per-side percent cap, not RW's voltage units.
// Returns false on invalid input, sensor fault, timeout, or mode cancellation.
bool boomerang(double x, double y, double headingDegrees, double timeoutMs,
               bool forwards = true, double lead = 0.4, double maxPower = 50);
