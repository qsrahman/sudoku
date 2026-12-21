#pragma once

#include <wx/event.h>

namespace sudoku::ui {

// Menu command id shared by the Game menu item and the header button.
inline constexpr int ID_SHOW_STATISTICS = wxID_HIGHEST + 100;

// Fired (and propagated up to the main frame) after any user action that may have changed the game.
wxDECLARE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);

// Fired when the user asks for a new game; GetInt() is the Difficulty as an int.
wxDECLARE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

}  // namespace sudoku::ui
