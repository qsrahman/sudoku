#pragma once

#include <filesystem>
#include <optional>

#include <wx/frame.h>
#include <wx/timer.h>

#include "app/GenerationWorker.h"
#include "game/GameSession.h"
#include "game/Settings.h"
#include "persistence/SettingsManager.h"
#include "ui/GamePanel.h"

class MainFrame : public wxFrame {
public:
    MainFrame();

private:
    enum MenuId { ID_RESTART = wxID_HIGHEST + 1, ID_PAUSE, ID_NOTES, ID_ERASE, ID_HINT, ID_REVEAL, ID_FILL_NOTES, ID_DIGIT_LOCK };
    enum TimerId { ID_CLOCK_TIMER = wxID_HIGHEST + 50, ID_AUTOSAVE_TIMER };

    void buildMenus();
    void bindMenuHandlers();

    // Starts generating a puzzle in the background. When `confirm` is set, first asks before abandoning an
    // unfinished game.
    void requestNewGame(sudoku::Difficulty difficulty, bool confirm);
    bool confirmDiscardingGame(const wxString& question, const wxString& action);
    void restartGame();
    // Replaces the current game with a generated puzzle, recording an unfinished one as abandoned.
    void startPuzzle(const sudoku::GeneratedPuzzle& puzzle);
    // Starts the puzzle that arrived while a dialog was open, if any.
    void startHeld();
    void warnGenerationFailed();
    // Drops the requested or held next puzzle: the player chose to replay the current one instead.
    void discardPendingPuzzle();

    // Refreshes every view of the game, lets the session save it, and reacts to it ending.
    void syncUi();
    void showEndDialog(const sudoku::GameSession::Finished& finished);

    void onPuzzleGenerated(wxThreadEvent& event);
    void onCharHook(wxKeyEvent& event);
    void onClose(wxCloseEvent& event);
    void onAbout();
    void showStatistics();
    void openSettings();
    void applySettings();
    void applyTheme();
    void applyPalette();

    // Persistence. GameSession decides when to save the game; it is also saved every 30 s and on close.
    void saveSettings();
    // The first failed write of a run is reported; later ones are silent.
    void noteWrite(bool succeeded);
    // Shows the warning if a failed write has not been reported yet.
    void warnWriteFailure();
    void restoreWindowGeometry();

    // Declared first: these read their files in their constructors, before the window is built.
    std::filesystem::path dataDir_;
    sudoku::GameSession session_;
    sudoku::SettingsManager settingsStore_;

    sudoku::GameController& controller_;  // session_'s, for moves and display
    sudoku::ui::GamePanel* panel_ = nullptr;
    sudoku::GenerationWorker worker_;  // joined (in its destructor) before this frame is destroyed
    wxTimer clockTimer_;
    wxTimer autosaveTimer_;
    // A puzzle that arrived while a dialog about the current game was open. It is kept for "New Game" rather
    // than replacing the game under the dialog.
    std::optional<sudoku::GeneratedPuzzle> held_;
    bool dialogOpen_ = false;
    enum class WriteWarning { None, Pending, Shown } writeWarning_ = WriteWarning::None;
    int currentRequest_ = 0;           // only the result of this request is accepted; older ones are stale
    sudoku::Settings settings_;
    std::optional<sudoku::WindowGeometry> window_;  // last normal window placement, as stored
};
