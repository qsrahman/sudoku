#pragma once

#include <chrono>
#include <optional>

#include <wx/window.h>

#include "game/GameState.h"

namespace sudoku::ui {

enum class CompletionChoice { NewGame, ReviewBoard };
enum class FailureChoice { Retry, NewGame, Dismissed };

// Modal summary shown when the board is completed. Escape reviews the board.
// `previousBest` is the best completed time for this difficulty before this game, if there was one.
CompletionChoice showCompletionDialog(wxWindow* parent, const GameState& state,
                                      std::chrono::steady_clock::duration elapsed,
                                      std::optional<std::chrono::milliseconds> previousBest);

// Modal shown when the mistake limit is reached. Escape leaves the failed board on screen, read-only.
FailureChoice showFailedDialog(wxWindow* parent, const GameState& state,
                               std::chrono::steady_clock::duration elapsed);

}  // namespace sudoku::ui
