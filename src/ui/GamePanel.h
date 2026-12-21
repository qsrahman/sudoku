#pragma once

#include <array>

#include <wx/panel.h>

#include "game/GameController.h"
#include "ui/SudokuBoardPanel.h"

class wxBoxSizer;
class wxButton;
class wxChoice;
class wxStaticText;
class wxToggleButton;

namespace sudoku::ui {

// The main game screen: header, board and control area. It shows what the controller says and forwards the
// user's actions to it; it contains no Sudoku rules. Starting a new game is a request to the main frame
// (EVT_NEW_GAME_REQUESTED) because it involves confirmation and background generation.
class GamePanel : public wxPanel {
public:
    GamePanel(wxWindow* parent, GameController& controller);

    // Re-reads the controller: counters, button states, status line and the board.
    void updateFromGame();
    // Re-reads just the clock.
    void updateTimer();
    void setGenerating(bool generating);
    Difficulty selectedDifficulty() const;
    void focusBoard();

    // Gameplay keys (digits, arrows, Backspace/Delete, N, Space/Enter to resume). Returns true if the key was
    // used. It declines whenever focus is in a control that needs the key itself (the difficulty dropdown).
    bool handleKey(wxKeyEvent& event);

private:
    void buildControls();
    void notifyChanged();
    void onSize(wxSizeEvent& event);

    GameController& controller_;
    SudokuBoardPanel* board_ = nullptr;
    wxBoxSizer* body_ = nullptr;
    wxChoice* difficulty_ = nullptr;
    wxStaticText* timeLabel_ = nullptr;
    wxStaticText* mistakesLabel_ = nullptr;
    wxStaticText* hintsLabel_ = nullptr;
    wxStaticText* statusLabel_ = nullptr;
    std::array<wxButton*, 9> digitButtons_{};
    wxToggleButton* notesButton_ = nullptr;
    wxButton* eraseButton_ = nullptr;
    wxButton* undoButton_ = nullptr;
    wxButton* redoButton_ = nullptr;
    wxButton* pauseButton_ = nullptr;
    bool generating_ = false;
};

}  // namespace sudoku::ui
