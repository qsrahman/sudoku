#pragma once

#include <array>
#include <vector>

#include <wx/panel.h>

#include "game/GameController.h"
#include "ui/FlatButton.h"
#include "ui/SudokuBoardPanel.h"

class wxBoxSizer;
class wxGridSizer;
class wxStaticText;

namespace sudoku::ui {

// The main game screen: the board and the control column. It shows what the controller says and forwards the
// user's actions to it; it contains no Sudoku rules. Starting a new game is a request to the main frame
// (EVT_NEW_GAME_REQUESTED) because it involves confirmation and background generation.
class GamePanel : public wxPanel {
public:
    GamePanel(wxWindow* parent, GameController& controller);

    // Re-reads the controller: counters, button states, status line and the board.
    void updateFromGame();
    // Re-reads just the clock.
    void updateTimer();
    // Forgets a "no hint available" message once the player does anything else.
    void clearHintMessage() { hintMessage_.clear(); }
    void setGenerating(bool generating);
    Difficulty selectedDifficulty() const { return difficulty_; }
    void focusBoard();
    void setDisplayOptions(const DisplayOptions& options) { board_->setDisplayOptions(options); }
    void setTimerVisible(bool visible);
    void setPalette(const Palette& palette);
    void setSelectedDifficulty(Difficulty difficulty);
    // Hint actions (buttons, menu and the H key share these). Each fires EVT_GAME_CHANGED.
    void hint();
    void revealValue();
    void fillNotes();

    // Gameplay keys (digits, arrows, Backspace/Delete, N, Space/Enter to resume). Returns true if the key was
    // used.
    bool handleKey(wxKeyEvent& event);

private:
    void buildControls();
    FlatButton* addButton(const wxString& label, const wxString& tip, FlatButton::Kind kind,
                          std::string icon = {});
    void chooseDifficulty();
    void sendMenuCommand(int id);
    void notifyChanged();
    void onSize(wxSizeEvent& event);
    // Arranges the controls as a column beside the board, or compactly below it.
    void arrangeControls(bool wide);

    GameController& controller_;
    SudokuBoardPanel* board_ = nullptr;
    wxBoxSizer* body_ = nullptr;
    wxBoxSizer* controls_ = nullptr;
    wxBoxSizer* top_ = nullptr;
    wxBoxSizer* tools_ = nullptr;  // two rows of actions beside the board, one row below it
    wxGridSizer* pad_ = nullptr;
    bool wide_ = true;
    Difficulty difficulty_ = Difficulty::Easy;
    std::vector<FlatButton*> buttons_;
    FlatButton* difficultyButton_ = nullptr;
    FlatButton* newGameButton_ = nullptr;
    wxStaticText* timeLabel_ = nullptr;
    wxStaticText* countersLabel_ = nullptr;
    wxStaticText* statusLabel_ = nullptr;
    wxStaticText* noteLabel_ = nullptr;  // the shown hint, or what notes mode does
    FlatButton* hintButton_ = nullptr;
    FlatButton* revealButton_ = nullptr;
    FlatButton* fillNotesButton_ = nullptr;
    wxString hintMessage_;
    std::array<FlatButton*, 9> digitButtons_{};
    FlatButton* notesButton_ = nullptr;
    FlatButton* eraseButton_ = nullptr;
    FlatButton* undoButton_ = nullptr;
    FlatButton* redoButton_ = nullptr;
    FlatButton* pauseButton_ = nullptr;
    wxColour background_;
    wxColour mutedText_;
    bool generating_ = false;
};

}  // namespace sudoku::ui
