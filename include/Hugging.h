#pragma once

// Autonomous-only forward wiggle. maxPower caps voltage as a percent of 12 V.
// Contact requires every drive motor to reach contactCurrentAmps while its
// absolute motor-shaft speed is at most maxContactSpeedRpm for 400 ms.
// Returns false on timeout, mode change, bad input, or unavailable feedback.
bool hugging(double timeoutMs = 2500, double maxPower = 20,
             double contactCurrentAmps = 0.8, double maxContactSpeedRpm = 20);
