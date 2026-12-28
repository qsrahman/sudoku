#include "app/MainFrame.h"

#include <algorithm>
#include <optional>
#include <utility>

#include <wx/aboutdlg.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/display.h>
#include <wx/sizer.h>
#include <wx/settings.h>
#include <wx/stdpaths.h>

#include "ui/GameDialogs.h"
#include "ui/GameEvents.h"
#include "ui/SettingsDialog.h"
#include "ui/StatisticsDialog.h"

using namespace sudoku;

namespace {

constexpr int kClockIntervalMs = 250;  // display refresh only; elapsed time comes from the controller
constexpr int kAutosaveIntervalMs = 30000;

std::filesystem::path appDataDirectory() {
    // Wide, not narrow: a narrow string is read as the ANSI code page on Windows, breaking non-ASCII names.
    return std::filesystem::path(wxStandardPaths::Get().GetUserDataDir().ToStdWstring());
}

// Runs a modal dialog with `open` set, so a puzzle that arrives meanwhile is held rather than started.
template <typename Show>
auto runModal(bool& open, Show show) {
    struct Reset {
        bool& flag;
        ~Reset() { flag = false; }
    } reset{ open };
    open = true;
    return show();
}

#ifdef __WXOSX__
constexpr const char* kRedoAccelerator = "\tCtrl+Shift+Z";
#else
constexpr const char* kRedoAccelerator = "\tCtrl+Y";
#endif

}  // namespace

MainFrame::MainFrame()
    : wxFrame(nullptr, wxID_ANY, wxTheApp->GetAppDisplayName()),
      dataDir_(appDataDirectory()),
      session_(dataDir_ / "saves"),
      settingsStore_(dataDir_),
      controller_(session_.controller()),
      worker_(this),
      clockTimer_(this, ID_CLOCK_TIMER),
      autosaveTimer_(this, ID_AUTOSAVE_TIMER) {
    SetClientSize(FromDIP(wxSize(960, 640)));
    SetMinClientSize(FromDIP(wxSize(420, 640)));

    session_.setWriteFailureHandler([this] { noteWrite(false); });
    buildMenus();

    panel_ = new ui::GamePanel(this, controller_);
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(panel_, 1, wxEXPAND);
    SetSizer(sizer);

    bindMenuHandlers();
    Bind(EVT_PUZZLE_GENERATED, &MainFrame::onPuzzleGenerated, this);
    Bind(ui::EVT_GAME_CHANGED, [this](wxCommandEvent&) { syncUi(); });
    Bind(ui::EVT_NEW_GAME_REQUESTED, [this](wxCommandEvent& event) {
        requestNewGame(static_cast<Difficulty>(event.GetInt()), true);
    });
    Bind(wxEVT_CHAR_HOOK, &MainFrame::onCharHook, this);
    Bind(wxEVT_CLOSE_WINDOW, &MainFrame::onClose, this);
    Bind(wxEVT_SYS_COLOUR_CHANGED, [this](wxSysColourChangedEvent& event) {
        applyPalette();  // the System theme follows the OS appearance live
        event.Skip();
    });
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { panel_->updateTimer(); }, ID_CLOCK_TIMER);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { session_.save(); }, ID_AUTOSAVE_TIMER);

    const StoredSettings& stored = settingsStore_.loaded();
    settings_ = stored.settings;
    window_ = stored.window;
    applySettings();
    panel_->setSelectedDifficulty(settings_.defaultDifficulty);
    restoreWindowGeometry();
    clockTimer_.Start(kClockIntervalMs);
    autosaveTimer_.Start(kAutosaveIntervalMs);

    // Resume the saved game (paused, so the player is ready); otherwise start a fresh one straight away.
    if (session_.restore()) {
        syncUi();
    } else {
        requestNewGame(settings_.defaultDifficulty, false);
    }
    panel_->focusBoard();
}

void MainFrame::buildMenus() {
    auto* game = new wxMenu;
    game->Append(wxID_NEW, "New Game\tCtrl+N");
    game->Append(ID_RESTART, "Restart\tCtrl+R");
    game->Append(ID_PAUSE, "Pause\tCtrl+P");
    game->Append(ui::ID_SHOW_STATISTICS, "Statistics...\tCtrl+T");
    game->AppendSeparator();
    game->Append(wxID_PREFERENCES, "Settings...\tCtrl+,");  // moves to the application menu on macOS
    game->AppendSeparator();
    game->Append(wxID_EXIT);  // moves to the application menu on macOS

    auto* edit = new wxMenu;
    edit->Append(wxID_UNDO, wxString("Undo\tCtrl+Z"));
    edit->Append(wxID_REDO, wxString("Redo") + kRedoAccelerator);
    edit->AppendSeparator();
    edit->Append(ID_HINT, "Hint (H)");
    edit->Append(ID_REVEAL, "Reveal Value");
    edit->Append(ID_FILL_NOTES, "Fill Notes");
    edit->AppendSeparator();
    edit->AppendCheckItem(ID_NOTES, "Notes Mode (N)");
    edit->AppendCheckItem(ID_DIGIT_LOCK, "Digit Lock (L)");
    edit->Append(ID_ERASE, "Erase Cell");

    auto* help = new wxMenu;
    help->Append(wxID_ABOUT);  // moves to the application menu on macOS

    auto* bar = new wxMenuBar;
    bar->Append(game, "&Game");
    bar->Append(edit, "&Edit");
    bar->Append(help, "&Help");
    SetMenuBar(bar);
}

void MainFrame::bindMenuHandlers() {
    // A menu item that changes the game: run it, then refresh every view and save.
    const auto bindAction = [this](int id, auto action) {
        Bind(wxEVT_MENU,
             [this, action](wxCommandEvent&) {
                 action();
                 syncUi();
             },
             id);
    };
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { requestNewGame(panel_->selectedDifficulty(), true); },
         wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { restartGame(); }, ID_RESTART);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    bindAction(ID_PAUSE, [this] { controller_.togglePause(); });
    bindAction(wxID_UNDO, [this] { controller_.undo(); });
    bindAction(wxID_REDO, [this] { controller_.redo(); });
    bindAction(ID_NOTES, [this] { controller_.toggleNotesMode(); });
    bindAction(ID_ERASE, [this] { controller_.eraseSelected(); });
    bindAction(ID_DIGIT_LOCK, [this] { controller_.toggleDigitLock(); });
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { onAbout(); }, wxID_ABOUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { openSettings(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { showStatistics(); }, ui::ID_SHOW_STATISTICS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { panel_->hint(); }, ID_HINT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { panel_->revealValue(); }, ID_REVEAL);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { panel_->fillNotes(); }, ID_FILL_NOTES);

    // Menu items are enabled only when their action can do something.
    const auto enableWhen = [this](int id, auto condition) {
        Bind(wxEVT_UPDATE_UI, [condition](wxUpdateUIEvent& event) { event.Enable(condition()); }, id);
    };
    const auto status = [this]() -> std::optional<GameStatus> {
        return controller_.game() ? std::optional<GameStatus>(controller_.game()->status) : std::nullopt;
    };
    enableWhen(wxID_UNDO, [this] { return controller_.canUndo(); });
    enableWhen(wxID_REDO, [this] { return controller_.canRedo(); });
    enableWhen(ID_RESTART, [this] { return controller_.hasGame(); });
    enableWhen(ID_PAUSE, [status] {
        return status() == GameStatus::Active || status() == GameStatus::Paused;
    });
    enableWhen(ID_ERASE, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_HINT, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_FILL_NOTES, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_REVEAL, [this] { return controller_.canReveal(); });
    Bind(wxEVT_UPDATE_UI,
         [this](wxUpdateUIEvent& event) {
             event.Check(controller_.notesMode());
             event.Enable(controller_.game() && controller_.game()->status == GameStatus::Active);
         },
         ID_NOTES);
    Bind(wxEVT_UPDATE_UI,
         [this](wxUpdateUIEvent& event) {
             event.Check(controller_.digitLock());
             event.Enable(controller_.game() && controller_.game()->status == GameStatus::Active);
         },
         ID_DIGIT_LOCK);
    Bind(wxEVT_UPDATE_UI,
         [this](wxUpdateUIEvent& event) {
             const bool paused = controller_.game() && controller_.game()->status == GameStatus::Paused;
             event.SetText(paused ? "Resume\tCtrl+P" : "Pause\tCtrl+P");
         },
         ID_PAUSE);
}

bool MainFrame::confirmDiscardingGame(const wxString& question, const wxString& action) {
    if (!settings_.confirmAbandon || !session_.unfinished()) {
        return true;
    }
    wxMessageDialog dialog(this, question, "Sudoku", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
    dialog.SetExtendedMessage("Your progress on the current puzzle will be lost.");
    dialog.SetYesNoLabels(action, "Keep Playing");
    const bool confirmed = runModal(dialogOpen_, [&] { return dialog.ShowModal() == wxID_YES; });
    if (!confirmed) {
        startHeld();  // an earlier, already confirmed request may have arrived meanwhile
    }
    return confirmed;
}

void MainFrame::startHeld() {
    if (held_) {
        startPuzzle(*std::exchange(held_, std::nullopt));
    }
}

void MainFrame::warnGenerationFailed() {
    wxMessageBox("Could not generate a puzzle. Try starting a new game again.", "Sudoku",
                 wxOK | wxICON_WARNING, this);
}

void MainFrame::requestNewGame(Difficulty difficulty, bool confirm) {
    if (confirm && !confirmDiscardingGame("Abandon this game and start a new one?", "New Game")) {
        return;
    }
    if (held_ && held_->difficulty.level == difficulty) {
        startHeld();
        return;
    }
    held_.reset();
    // The current game stays playable (and its clock keeps running) until the new puzzle arrives. Starting
    // another request cancels the previous one.
    currentRequest_ = worker_.start(difficulty);
    panel_->setGenerating(true);
}

void MainFrame::restartGame() {
    if (!controller_.hasGame() ||
        !confirmDiscardingGame("Restart this puzzle from the beginning?", "Restart")) {
        return;
    }
    discardPendingPuzzle();
    controller_.restart();
    syncUi();
    panel_->focusBoard();
}

void MainFrame::onPuzzleGenerated(wxThreadEvent& event) {
    if (event.GetInt() != currentRequest_) {
        return;  // a newer request replaced this one
    }
    panel_->setGenerating(false);
    const auto result = event.GetPayload<std::optional<GeneratedPuzzle>>();
    if (!result) {
        warnGenerationFailed();
    } else if (dialogOpen_) {
        held_ = *result;
    } else {
        startPuzzle(*result);
    }
}

void MainFrame::startPuzzle(const GeneratedPuzzle& puzzle) {
    if (!session_.start(puzzle)) {
        warnGenerationFailed();
        syncUi();
        return;
    }
    syncUi();
    panel_->focusBoard();
}

void MainFrame::discardPendingPuzzle() {
    worker_.cancel();
    currentRequest_ = 0;  // ignore a result already queued
    held_.reset();
    panel_->setGenerating(false);
}

void MainFrame::syncUi() {
    panel_->clearHintMessage();
    panel_->updateFromGame();
    if (const auto finished = session_.sync()) {
        // Not from inside the event that ended the game.
        CallAfter([this, finished = *finished] { showEndDialog(finished); });
    }
}

void MainFrame::showEndDialog(const GameSession::Finished& finished) {
    const auto& game = controller_.game();
    if (!game || game->status != finished.status) {
        return;  // the game moved on while the dialog was pending
    }
    if (finished.status == GameStatus::Completed) {
        const auto choice = runModal(dialogOpen_, [&] {
            return ui::showCompletionDialog(this, *game, controller_.elapsed(), finished.previousBest);
        });
        if (choice == ui::CompletionChoice::NewGame) {
            requestNewGame(panel_->selectedDifficulty(), false);
        }
    } else {
        const auto choice =
            runModal(dialogOpen_, [&] { return ui::showFailedDialog(this, *game, controller_.elapsed()); });
        switch (choice) {
            case ui::FailureChoice::Retry:
                discardPendingPuzzle();
                controller_.restart();
                syncUi();
                break;
            case ui::FailureChoice::NewGame: requestNewGame(panel_->selectedDifficulty(), false); break;
            case ui::FailureChoice::Dismissed: break;
        }
    }
    // A puzzle asked for before the game ended, which arrived while the dialog was open: without this the
    // request would be lost (had it arrived after the dialog closed, it would have started).
    startHeld();
    panel_->focusBoard();
}

void MainFrame::onCharHook(wxKeyEvent& event) {
    if (!panel_->handleKey(event)) {
        event.Skip();
    }
}

void MainFrame::onClose(wxCloseEvent& event) {
    clockTimer_.Stop();
    autosaveTimer_.Stop();
    discardPendingPuzzle();  // joins the generator before anything it posts to can disappear
    session_.save();
    saveSettings();
    if (writeFailed_) {
        warnWriteFailure();  // now: a queued warning would be dropped with the frame
    }
    event.Skip();      // continue with the default close, which destroys the frame
}

void MainFrame::openSettings() {
    Settings edited = settings_;
    if (!ui::showSettingsDialog(this, edited)) {
        return;
    }
    const bool difficultyChanged = edited.defaultDifficulty != settings_.defaultDifficulty;
    settings_ = edited;
    applySettings();
    saveSettings();
    if (difficultyChanged) {
        panel_->setSelectedDifficulty(settings_.defaultDifficulty);
    }
    syncUi();
}

void MainFrame::applySettings() {
    GameRules rules;
    rules.mistakeLimit = settings_.mistakeLimit;
    controller_.setRules(rules);
    panel_->setDisplayOptions({ settings_.highlightConflicts, settings_.checkIncorrect });
    panel_->setTimerVisible(settings_.showTimer);
    applyTheme();
}

void MainFrame::applyTheme() {
    // Only call this for a settings change: SetAppearance() itself raises wxEVT_SYS_COLOUR_CHANGED, so calling
    // it from that event's handler recurses until the stack overflows.
    // Where the toolkit supports it (macOS, GTK), the native menus and dialogs switch appearance too.
    using Appearance = wxApp::Appearance;
    const Appearance requested = settings_.theme == Theme::Light  ? Appearance::Light
                                 : settings_.theme == Theme::Dark ? Appearance::Dark
                                                                  : Appearance::System;
    wxTheApp->SetAppearance(requested);  // where unsupported, only our own surfaces change
    applyPalette();
}

void MainFrame::applyPalette() {
    const bool dark = settings_.theme == Theme::Dark ||
                      (settings_.theme == Theme::System && wxSystemSettings::GetAppearance().IsDark());
    panel_->setPalette(dark ? ui::darkPalette() : ui::lightPalette());
    Refresh();
}

void MainFrame::showStatistics() {
    if (ui::showStatisticsDialog(this, session_.statistics()) && !session_.resetStatistics()) {
        wxMessageBox("The statistics file could not be deleted.", "Sudoku", wxOK | wxICON_WARNING, this);
    }
}

void MainFrame::noteWrite(bool succeeded) {
    if (!succeeded && !writeFailed_) {
        writeFailed_ = true;
        CallAfter([this] { warnWriteFailure(); });  // not from inside the event that caused the write
    }
}

void MainFrame::warnWriteFailure() {
    if (writeWarned_) {
        return;
    }
    writeWarned_ = true;
    wxMessageBox("Your game, settings or statistics could not be saved. Check that this folder is writable "
                 "and the disk has space:\n\n" +
                     wxString(dataDir_.wstring()),
                 "Sudoku", wxOK | wxICON_WARNING, this);
}

void MainFrame::saveSettings() {
    if (!IsMaximized() && !IsIconized() && !IsFullScreen()) {  // otherwise keep the last normal geometry
        window_ = WindowGeometry{ GetPosition().x, GetPosition().y, GetSize().x, GetSize().y };
    }
    noteWrite(settingsStore_.save({ settings_, window_ }));
}

void MainFrame::restoreWindowGeometry() {
    if (const auto& window = window_) {
        const wxSize minimum = GetMinSize();
        const wxSize size(std::max(window->width, minimum.x), std::max(window->height, minimum.y));
        // Only trust the position if it is still on a connected display (monitors come and go).
        if (wxDisplay::GetFromPoint(wxPoint(window->x + 20, window->y + 20)) != wxNOT_FOUND) {
            SetSize(wxRect(wxPoint(window->x, window->y), size));
            return;
        }
        SetSize(size);
    }
    Centre();
}

void MainFrame::onAbout() {
    wxAboutDialogInfo info;
    info.SetVersion(SUDOKU_VERSION);
    info.SetDescription("An offline Sudoku game. Gameplay, hints and statistics all work without a network.");
    wxAboutBox(info, this);
}
