#pragma once

#include <wx/bmpbndl.h>
#include <wx/colour.h>
#include <wx/window.h>

namespace sudoku::ui {

enum class Icon { Stats, Settings, Pause, Play, Undo, Erase, Notes, Hint };

// A stroked line icon in `colour`, sized for a button of `window` (device-independent pixels, so it is sharp on
// high-density displays). `filled` also fills the shape.
wxBitmapBundle makeIcon(Icon icon, const wxColour& colour, const wxWindow& window, bool filled = false);

}  // namespace sudoku::ui
