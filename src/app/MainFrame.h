#pragma once

#include <filesystem>
#include <optional>

#include <wx/frame.h>
#include <wx/timer.h>

#include "app/GenerationWorker.h"
#include "game/GameController.h"
#include "game/Settings.h"
#include "persistence/SaveManager.h"
#include "persistence/SettingsManager.h"
#include "persistence/StatisticsManager.h"
#include "ui/GamePanel.h"

class MainFrame : public wxFrame {
public:
    MainFrame();

private:
    enum MenuId { ID_RESTART = wxID_HIGHEST + 1, ID_PAUSE, ID_NOTES, ID_ERASE, ID_HINT, ID_REVEAL, ID_FILL_NOTES };
    enum TimerId { ID_CLOCK_TIMER = wxID_HIGHEST + 50, ID_AUTOSAVE_TIMER };

    void buildMenus();
    void bindMenuHandlers();

    // Starts generating a puzzle in the background. When `confirm` is set, first asks before abandoning an
    // unfinished game.
    void requestNewGame(sudoku::Difficulty difficulty, bool confirm);
    bool unfinished() const;
    bool confirmDiscardingGame(const wxString& question, const wxString& action);
    void restartGame();
    // Replaces the current game with a generated puzzle, recording an unfinished one as abandoned.
    void startPuzzle(const sudoku::GeneratedPuzzle& puzzle);
    // Drops the requested or held next puzzle: the player chose to replay the current one instead.
    void discardPendingPuzzle();

    // Refreshes every view of the game and reacts to a change of status (completion, failure).
    void syncUi();
    void showEndDialog(sudoku::GameStatus status);

    void onPuzzleGenerated(wxThreadEvent& event);
    void onCharHook(wxKeyEvent& event);
    void onClose(wxCloseEvent& event);
    void onAbout();
    void showStatistics();
    void openSettings();
    void applySettings();
    void applyTheme();
    void applyPalette();

    // Persistence. The game is saved after each change to values, notes, status or counters (not for
    // selection-only changes), every 30 s while running, and on close.
    void saveGame(bool force);
    void saveSettings();
    // The first failed write of a run is reported; later ones are silent.
    void noteWrite(bool succeeded);
    void warnWriteFailure();
    sudoku::GameRecord makeRecord(sudoku::GameOutcome outcome) const;
    void restoreWindowGeometry();

    // Declared first: the managers read their files in their constructors, before the window is built.
    std::filesystem::path dataDir_;
    sudoku::SaveManager saves_;
    sudoku::SettingsManager settingsStore_;
    sudoku::StatisticsManager log_;

    sudoku::GameController controller_;
    sudoku::ui::GamePanel* panel_ = nullptr;
    sudoku::GenerationWorker worker_;  // joined (in its destructor) before this frame is destroyed
    wxTimer clockTimer_;
    wxTimer autosaveTimer_;
    std::optional<sudoku::GameState> lastSaved_;
    std::optional<std::chrono::milliseconds> previousBest_;  // best time before the game just completed
    // A puzzle that arrived while a dialog about the current game was open. It is kept for "New Game" rather
    // than replacing the game under the dialog.
    std::optional<sudoku::GeneratedPuzzle> held_;
    bool dialogOpen_ = false;
    bool writeFailed_ = false;
    bool writeWarned_ = false;
    int currentRequest_ = 0;           // only the result of this request is accepted; older ones are stale
    bool generating_ = false;
    bool nativeThemed_ = false;  // whether the toolkit switched native controls to the chosen theme
    sudoku::GameStatus shownStatus_ = sudoku::GameStatus::Active;
    sudoku::Settings settings_;        // in memory only until Phase 8 adds persistence
};
