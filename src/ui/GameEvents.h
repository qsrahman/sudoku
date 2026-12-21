#pragma once

#include <wx/event.h>

namespace sudoku::ui {

// Fired (and propagated up to the main frame) after any user action that may have changed the game.
wxDECLARE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);

// Fired when the user asks for a new game; GetInt() is the Difficulty as an int.
wxDECLARE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

}  // namespace sudoku::ui
