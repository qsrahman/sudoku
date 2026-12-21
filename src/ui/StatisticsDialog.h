#pragma once

#include <wx/window.h>

#include "game/Statistics.h"

namespace sudoku::ui {

// Modal statistics view. Returns true if the user confirmed "Reset statistics" (the caller deletes the
// records); the dialog itself changes nothing.
bool showStatisticsDialog(wxWindow* parent, const Statistics& stats);

}  // namespace sudoku::ui
