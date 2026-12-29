#pragma once

namespace vex {
class competition;
}

void updateRobotDisplay(vex::competition& competitionState);
void resetAutonDisplay();
void logAutonAction(const char* action, double value = 0, const char* units = nullptr);
