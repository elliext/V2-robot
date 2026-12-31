#pragma once

// Call every driver arm-control tick, passing true on driver-control entry.
// Returns true while it owns the arm; skip manual/idle hold commands that tick.
// Conditions, recency tracking, and non-blocking lift control are internal.
bool autoArmLift(bool resetState = false);
