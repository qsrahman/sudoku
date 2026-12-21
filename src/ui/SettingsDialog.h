#pragma once

#include <wx/window.h>

#include "game/Settings.h"

namespace sudoku::ui {

// Modal settings editor. Returns true (and updates `settings`) only if the user pressed OK.
bool showSettingsDialog(wxWindow* parent, Settings& settings);

}  // namespace sudoku::ui
