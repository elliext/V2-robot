#pragma once
#include <vex.h>

void motorizedToggleing(bool resetHold = false);
void passiveToggleing();
int toggleTask(void* competition);
enum class ToggleSide { Both, Left, Right };
bool activeToggle(vex::competition& competition, bool redAlliance,
                  ToggleSide side = ToggleSide::Both);
void updateOpticalDisplay(bool showBrain = false, bool forceRefresh = false);
void enableToggleLights();

// Enable after configuring the optical sensor and tuning passive-toggle motion.
// bool passiveToggle(bool redAlliance);
