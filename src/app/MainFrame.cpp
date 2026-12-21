#include "app/MainFrame.h"

#include <optional>

#include <wx/aboutdlg.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>

#include "sudoku/AppInfo.h"
#include "ui/GameDialogs.h"
#include "ui/GameEvents.h"
#include "ui/SettingsDialog.h"

using namespace sudoku;

namespace {

constexpr int kClockIntervalMs = 250;  // display refresh only; elapsed time comes from the controller

#ifdef __WXOSX__
constexpr const char* kRedoAccelerator = "\tCtrl+Shift+Z";
#else
constexpr const char* kRedoAccelerator = "\tCtrl+Y";
#endif

}  // namespace

MainFrame::MainFrame()
    : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(appName().data(), appName().size())),
      worker_(this),
      clockTimer_(this) {
    SetClientSize(FromDIP(wxSize(960, 640)));
    SetMinClientSize(FromDIP(wxSize(420, 640)));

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
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { panel_->updateTimer(); });

    applySettings();
    panel_->setSelectedDifficulty(settings_.defaultDifficulty);
    Centre();
    clockTimer_.Start(kClockIntervalMs);
    requestNewGame(Difficulty::Easy, false);  // no saved game yet: start one straight away
    panel_->focusBoard();
}

void MainFrame::buildMenus() {
    auto* game = new wxMenu;
    game->Append(wxID_NEW, "New Game\tCtrl+N");
    game->Append(ID_RESTART, "Restart\tCtrl+R");
    game->Append(ID_PAUSE, "Pause\tCtrl+P");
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
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { requestNewGame(panel_->selectedDifficulty(), true); },
         wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { restartGame(); }, ID_RESTART);
    Bind(wxEVT_MENU,
         [this](wxCommandEvent&) {
             if (controller_.game() && controller_.game()->status == GameStatus::Paused) {
                 controller_.resume();
             } else {
                 controller_.pause();
             }
             syncUi();
         },
         ID_PAUSE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(wxEVT_MENU,
         [this](wxCommandEvent&) {
             controller_.undo();
             syncUi();
         },
         wxID_UNDO);
    Bind(wxEVT_MENU,
         [this](wxCommandEvent&) {
             controller_.redo();
             syncUi();
         },
         wxID_REDO);
    Bind(wxEVT_MENU,
         [this](wxCommandEvent&) {
             controller_.toggleNotesMode();
             syncUi();
         },
         ID_NOTES);
    Bind(wxEVT_MENU,
         [this](wxCommandEvent&) {
             controller_.eraseSelected();
             syncUi();
         },
         ID_ERASE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { onAbout(); }, wxID_ABOUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { openSettings(); }, wxID_PREFERENCES);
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
    enableWhen(ID_NOTES, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_ERASE, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_HINT, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_FILL_NOTES, [status] { return status() == GameStatus::Active; });
    enableWhen(ID_REVEAL, [this] {
        const auto& game = controller_.game();
        if (!game || game->status != GameStatus::Active || !game->selected) {
            return false;
        }
        const int cell = *game->selected;
        return !controller_.isClue(cell) && (controller_.valueAt(cell) == 0 || controller_.isIncorrect(cell));
    });
    Bind(wxEVT_UPDATE_UI,
         [this](wxUpdateUIEvent& event) {
             event.Check(controller_.notesMode());
             event.Enable(controller_.game() && controller_.game()->status == GameStatus::Active);
         },
         ID_NOTES);
    Bind(wxEVT_UPDATE_UI,
         [this](wxUpdateUIEvent& event) {
             const bool paused = controller_.game() && controller_.game()->status == GameStatus::Paused;
             event.SetText(paused ? "Resume\tCtrl+P" : "Pause\tCtrl+P");
         },
         ID_PAUSE);
}

bool MainFrame::unfinished() const {
    const auto& game = controller_.game();
    return game && (game->status == GameStatus::Active || game->status == GameStatus::Paused);
}

bool MainFrame::confirmDiscardingGame(const wxString& question, const wxString& action) {
    if (!settings_.confirmAbandon || !unfinished()) {
        return true;
    }
    wxMessageDialog dialog(this, question, "Sudoku", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
    dialog.SetExtendedMessage("Your progress on the current puzzle will be lost.");
    dialog.SetYesNoLabels(action, "Keep Playing");
    return dialog.ShowModal() == wxID_YES;
}

void MainFrame::requestNewGame(Difficulty difficulty, bool confirm) {
    if (confirm && !confirmDiscardingGame("Abandon this game and start a new one?", "New Game")) {
        return;
    }
    // The current game stays playable (and its clock keeps running) until the new puzzle arrives. Starting
    // another request cancels the previous one.
    currentRequest_ = worker_.start(difficulty);
    generating_ = true;
    panel_->setGenerating(true);
}

void MainFrame::restartGame() {
    if (!controller_.hasGame() ||
        !confirmDiscardingGame("Restart this puzzle from the beginning?", "Restart")) {
        return;
    }
    controller_.restart();
    syncUi();
    panel_->focusBoard();
}

void MainFrame::onPuzzleGenerated(wxThreadEvent& event) {
    if (event.GetInt() != currentRequest_) {
        return;  // a newer request replaced this one
    }
    generating_ = false;
    const auto result = event.GetPayload<std::optional<GeneratedPuzzle>>();
    panel_->setGenerating(false);
    if (!result || !controller_.startGame(*result)) {
        wxMessageBox("Could not generate a puzzle. Try starting a new game again.", "Sudoku",
                     wxOK | wxICON_WARNING, this);
        syncUi();
        return;
    }
    controller_.clearSelection();
    shownStatus_ = GameStatus::Active;
    syncUi();
    panel_->focusBoard();
}

void MainFrame::syncUi() {
    panel_->clearHintMessage();
    panel_->updateFromGame();
    if (!controller_.game()) {
        return;
    }
    const GameStatus status = controller_.game()->status;
    if (status != shownStatus_) {
        shownStatus_ = status;
        if (status == GameStatus::Completed || status == GameStatus::Failed) {
            CallAfter([this, status] { showEndDialog(status); });  // not from inside the event that caused it
        }
    }
}

void MainFrame::showEndDialog(GameStatus status) {
    const auto& game = controller_.game();
    if (!game || game->status != status) {
        return;  // the game moved on while the dialog was pending
    }
    if (status == GameStatus::Completed) {
        if (ui::showCompletionDialog(this, *game, controller_.elapsed()) == ui::CompletionChoice::NewGame) {
            requestNewGame(panel_->selectedDifficulty(), false);
        }
    } else {
        switch (ui::showFailedDialog(this, *game, controller_.elapsed())) {
            case ui::FailureChoice::Retry:
                controller_.restart();
                shownStatus_ = GameStatus::Active;
                syncUi();
                break;
            case ui::FailureChoice::NewGame: requestNewGame(panel_->selectedDifficulty(), false); break;
            case ui::FailureChoice::Dismissed: break;
        }
    }
    panel_->focusBoard();
}

void MainFrame::onCharHook(wxKeyEvent& event) {
    if (!panel_->handleKey(event)) {
        event.Skip();
    }
}

void MainFrame::onClose(wxCloseEvent& event) {
    clockTimer_.Stop();
    worker_.cancel();  // join the generator before anything it posts to can disappear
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
    if (difficultyChanged) {
        panel_->setSelectedDifficulty(settings_.defaultDifficulty);
    }
    syncUi();
}

void MainFrame::applySettings() {
    GameRules rules;
    rules.mistakeLimit = settings_.mistakeLimit;
    rules.removePeerNotes = settings_.removePeerNotes;
    controller_.setRules(rules);
    panel_->setDisplayOptions({ settings_.highlightConflicts, settings_.checkIncorrect });
    panel_->setTimerVisible(settings_.showTimer);
}

void MainFrame::onAbout() {
    wxAboutDialogInfo info;
    info.SetName(wxString::FromUTF8(appName().data(), appName().size()));
    info.SetVersion(wxString::FromUTF8(appVersion().data(), appVersion().size()));
    info.SetDescription("An offline Sudoku game. Gameplay, hints and statistics all work without a network.");
    wxAboutBox(info, this);
}
