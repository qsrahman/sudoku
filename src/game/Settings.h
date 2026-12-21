#pragma once

#include "sudoku/DifficultyEvaluator.h"

namespace sudoku {

// User preferences (SPECS section 15; window geometry is stored separately). Defaults are the specified ones.
enum class Theme { System, Light, Dark };

struct Settings {
    Theme theme = Theme::System;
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
