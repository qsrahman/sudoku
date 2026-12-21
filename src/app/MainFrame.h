#pragma once

#include <wx/frame.h>
#include <wx/timer.h>

#include "app/GenerationWorker.h"
#include "game/GameController.h"
#include "ui/GamePanel.h"

class MainFrame : public wxFrame {
public:
    MainFrame();

private:
    enum MenuId { ID_RESTART = wxID_HIGHEST + 1, ID_PAUSE, ID_NOTES, ID_ERASE };

    void buildMenus();
    void bindMenuHandlers();

    // Starts generating a puzzle in the background. When `confirm` is set, first asks before abandoning an
    // unfinished game.
    void requestNewGame(sudoku::Difficulty difficulty, bool confirm);
    bool unfinished() const;
    bool confirmDiscardingGame(const wxString& question, const wxString& action);
    void restartGame();

    // Refreshes every view of the game and reacts to a change of status (completion, failure).
    void syncUi();
    void showEndDialog(sudoku::GameStatus status);

    void onPuzzleGenerated(wxThreadEvent& event);
    void onCharHook(wxKeyEvent& event);
    void onClose(wxCloseEvent& event);
    void onAbout();

    sudoku::GameController controller_;
    sudoku::ui::GamePanel* panel_ = nullptr;
    sudoku::GenerationWorker worker_;  // joined (in its destructor) before this frame is destroyed
    wxTimer clockTimer_;
    int currentRequest_ = 0;           // only the result of this request is accepted; older ones are stale
    bool generating_ = false;
    sudoku::GameStatus shownStatus_ = sudoku::GameStatus::Active;
    bool confirmAbandon_ = true;       // becomes a setting in Phase 7
};
