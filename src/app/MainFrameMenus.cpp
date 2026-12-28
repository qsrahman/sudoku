// The menu bar of MainFrame: its items, their enabled state and what they do.
#include "app/MainFrame.h"

#include <optional>

#include <wx/menu.h>

#include "ui/GameEvents.h"

using namespace sudoku;

namespace {

#ifdef __WXOSX__
constexpr const char* kRedoAccelerator = "\tCtrl+Shift+Z";
#else
constexpr const char* kRedoAccelerator = "\tCtrl+Y";
#endif

}  // namespace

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
