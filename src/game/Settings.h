#pragma once

#include "sudoku/DifficultyEvaluator.h"

namespace sudoku {

// User preferences that affect gameplay (SPECS section 15). Theme and window geometry are added where they
// are implemented. Defaults are the specified ones.
struct Settings {
    Difficulty defaultDifficulty = Difficulty::Easy;
    bool highlightConflicts = true;
    bool checkIncorrect = false;  // display only: mistakes are always counted
    int mistakeLimit = 0;         // 0 = unlimited
    bool removePeerNotes = false;
    bool showTimer = true;
    bool confirmAbandon = true;

    bool operator==(const Settings&) const = default;
};

inline constexpr int kMaxMistakeLimit = 99;

}  // namespace sudoku
