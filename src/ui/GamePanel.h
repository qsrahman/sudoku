#pragma once

#include <array>
#include <functional>

#include <wx/bmpbndl.h>
#include <wx/panel.h>
#include <wx/sizer.h>

#include "game/GameController.h"
#include "ui/SudokuBoardPanel.h"

class wxBitmapButton;
class wxBoxSizer;
class wxButton;
class wxChoice;
class wxGridSizer;
class wxStaticText;
class wxToggleButton;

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
    Difficulty selectedDifficulty() const;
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
    void buildHeader();
    void buildClock();
    void buildNumberPad();
    void buildActions();
    void buildNewGameAndNote();
    void bindAction(wxWindow* button, std::function<void()> action, const wxEventTypeTag<wxCommandEvent>& type,
                    bool notify = true);
    wxBitmapButton* makeIconButton(const wxString& tip);
    // Redraws the icons and digit labels in the current palette's colours.
    void applyButtonColours();
    void updateDigitLabels();
    wxString digitCaption(int left, bool locked) const;
    wxString statusText() const;
    wxString noteText() const;
    // Shows the pause/play and notes icons for the current state. Only touches a button whose icon changed,
    // unless `force` (after the palette changed).
    void updateStateIcons(bool force = false);
    void sendMenuCommand(int id);
    void notifyChanged();
    void onSize(wxSizeEvent& event);
    // Arranges the controls as a column beside the board, or compactly below it.
    void arrangeControls(bool wide);

    GameController& controller_;
    SudokuBoardPanel* board_ = nullptr;
    wxBoxSizer* body_ = nullptr;
    wxBoxSizer* controls_ = nullptr;
    // "New game" sits in one of two slots, which are empty (and take no room) while it is in the other.
    wxBoxSizer* newGameBelow_ = nullptr;   // under the buttons, in the wide arrangement
    wxBoxSizer* newGameBeside_ = nullptr;  // beside the difficulty, in the stacked one
    wxSizerItem* headerSpacer_ = nullptr;  // the header's stretch space, and the slot beside the difficulty:
    wxSizerItem* besideItem_ = nullptr;    // whichever of the two is not empty takes the spare width
    wxGridSizer* pad_ = nullptr;
    bool wide_ = true;
    wxChoice* difficultyChoice_ = nullptr;
    wxButton* newGameButton_ = nullptr;
    wxBitmapButton* statsButton_ = nullptr;
    wxBitmapButton* settingsButton_ = nullptr;
    wxStaticText* timeLabel_ = nullptr;
    wxStaticText* countersLabel_ = nullptr;
    wxStaticText* statusLabel_ = nullptr;
    wxStaticText* noteLabel_ = nullptr;  // the shown hint, or what notes mode does
    wxButton* hintButton_ = nullptr;
    wxButton* revealButton_ = nullptr;
    wxButton* fillNotesButton_ = nullptr;
    wxString hintMessage_;
    std::array<wxButton*, 9> digitButtons_{};
    wxToggleButton* notesButton_ = nullptr;
    wxToggleButton* lockButton_ = nullptr;
    wxButton* eraseButton_ = nullptr;
    wxButton* undoButton_ = nullptr;
    wxButton* redoButton_ = nullptr;
    wxBitmapButton* pauseButton_ = nullptr;
    Palette palette_ = lightPalette();
    // The icons that change with the game, drawn once per palette.
    struct StateIcons {
        wxBitmapBundle pause, play, notes, notesOn;
    } icons_;
    bool showsPlay_ = false;
    bool showsNotesOn_ = false;
    bool generating_ = false;
};

}  // namespace sudoku::ui
