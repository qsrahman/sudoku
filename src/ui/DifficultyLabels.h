#pragma once

#include <string>

#include <wx/arrstr.h>
#include <wx/string.h>

#include "sudoku/DifficultyEvaluator.h"

namespace sudoku::ui {

inline wxString difficultyLabel(Difficulty difficulty) {
    return wxString::FromUTF8(std::string(difficultyName(difficulty)));
}

// All levels, easiest first, so that a dropdown's selection index is the Difficulty value.
inline wxArrayString difficultyLabels() {
    wxArrayString labels;
    for (int d = 0; d < kDifficultyCount; ++d) {
        labels.Add(difficultyLabel(static_cast<Difficulty>(d)));
    }
    return labels;
}

}  // namespace sudoku::ui
