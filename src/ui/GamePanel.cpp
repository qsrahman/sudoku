#include "ui/GamePanel.h"

#include <optional>
#include <string>

#include <wx/button.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>
#include <wx/wrapsizer.h>

#include "game/TimeFormat.h"
#include "ui/GameEvents.h"

namespace sudoku::ui {

wxDEFINE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

namespace {

// Below this client width the controls move under the board instead of beside it.
constexpr int kSideBySideMinWidthDip = 700;
constexpr int kSpacingDip = 10;

wxString text(const std::string& utf8) {
    return wxString::FromUTF8(utf8);
}

wxFont scaledFont(const wxFont& base, double factor, wxFontWeight weight) {
    wxFont font = base;
    font.SetFractionalPointSize(base.GetFractionalPointSize() * factor);
    font.SetWeight(weight);
    return font;
}

}  // namespace

GamePanel::GamePanel(wxWindow* parent, GameController& controller)
    : wxPanel(parent, wxID_ANY), controller_(controller) {
    const int spacing = FromDIP(kSpacingDip);
    auto* root = new wxBoxSizer(wxVERTICAL);

    // Header: identity, difficulty and new game.
    auto* header = new wxBoxSizer(wxHORIZONTAL);
    title_ = new wxStaticText(this, wxID_ANY, "Sudoku");
    title_->SetFont(scaledFont(title_->GetFont(), 1.6, wxFONTWEIGHT_BOLD));
    header->Add(title_, wxSizerFlags().CenterVertical());
    header->AddStretchSpacer(1);  // keeps the buttons right-aligned while the title is hidden

    difficulty_ = new wxChoice(this, wxID_ANY);
    for (int d = 0; d < kDifficultyCount; ++d) {
        difficulty_->Append(text(std::string(difficultyName(static_cast<Difficulty>(d)))));
    }
    difficulty_->SetSelection(static_cast<int>(Difficulty::Easy));
    difficulty_->SetToolTip("Difficulty of the next game");
    header->Add(difficulty_, wxSizerFlags().CenterVertical().Border(wxLEFT, spacing));

    auto* newGame = new wxButton(this, wxID_ANY, "New Game");
    newGame->SetToolTip("Start a new game at the selected difficulty");
    header->Add(newGame, wxSizerFlags().CenterVertical().Border(wxLEFT, spacing));
    auto* statsButton = new wxButton(this, wxID_ANY, "Statistics");
    statsButton->SetToolTip("Show your statistics");
    header->Add(statsButton, wxSizerFlags().CenterVertical().Border(wxLEFT, spacing));
    auto* settingsButton = new wxButton(this, wxID_PREFERENCES, "Settings");
    settingsButton->SetToolTip("Open settings");
    header->Add(settingsButton, wxSizerFlags().CenterVertical().Border(wxLEFT, spacing));
    root->Add(header, wxSizerFlags().Expand().Border(wxALL, spacing));

    // Body: the board with the controls beside it (or below it when narrow).
    board_ = new SudokuBoardPanel(this, controller_);
    body_ = new wxBoxSizer(wxHORIZONTAL);
    wxSizerItem* boardItem = body_->Add(board_, 1, wxSHAPED | wxALIGN_CENTER | wxALL, spacing);
    boardItem->SetRatio(1.0f);  // keep the board square
    buildControls();
    root->Add(body_, 1, wxEXPAND);
    SetSizer(root);

    statsButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxCommandEvent event(wxEVT_MENU, ID_SHOW_STATISTICS);  // same path as the menu item
        event.SetEventObject(this);
        GetParent()->GetEventHandler()->ProcessEvent(event);
    });
    settingsButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxCommandEvent event(wxEVT_MENU, wxID_PREFERENCES);  // same path as the menu item
        event.SetEventObject(this);
        GetParent()->GetEventHandler()->ProcessEvent(event);
    });
    newGame->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxCommandEvent event(EVT_NEW_GAME_REQUESTED, GetId());
        event.SetEventObject(this);
        event.SetInt(static_cast<int>(selectedDifficulty()));
        ProcessWindowEvent(event);
    });
    Bind(wxEVT_SIZE, &GamePanel::onSize, this);
    updateFromGame();
}

void GamePanel::buildControls() {
    const int spacing = FromDIP(kSpacingDip);
    auto* controls = new wxBoxSizer(wxVERTICAL);

    timeLabel_ = new wxStaticText(this, wxID_ANY, "0:00");
    timeLabel_->SetFont(scaledFont(timeLabel_->GetFont(), 2.2, wxFONTWEIGHT_BOLD));
    timeLabel_->SetToolTip("Elapsed time");
    timeLabel_->SetName("Elapsed time");
    info_ = new wxBoxSizer(wxVERTICAL);  // time, counters and status: a column beside the board, a row below
    info_->Add(timeLabel_, wxSizerFlags().Border(wxBOTTOM | wxRIGHT, spacing / 2));

    auto* counters = new wxBoxSizer(wxHORIZONTAL);
    mistakesLabel_ = new wxStaticText(this, wxID_ANY, "Mistakes: 0");
    mistakesLabel_->SetToolTip("Wrong entries are counted even when they are not highlighted");
    hintsLabel_ = new wxStaticText(this, wxID_ANY, "Hints: 0");
    counters->Add(mistakesLabel_);
    counters->AddSpacer(spacing * 2);
    counters->Add(hintsLabel_);
    info_->Add(counters, wxSizerFlags().Border(wxBOTTOM | wxRIGHT, spacing / 2).CenterVertical());

    statusLabel_ = new wxStaticText(this, wxID_ANY, "");
    statusLabel_->SetFont(scaledFont(statusLabel_->GetFont(), 1.0, wxFONTWEIGHT_BOLD));
    info_->Add(statusLabel_, wxSizerFlags().Border(wxBOTTOM, spacing).CenterVertical());
    controls->Add(info_, wxSizerFlags().Expand());

    // Number pad.
    pad_ = new wxGridSizer(3, 3, FromDIP(6), FromDIP(6));
    for (int digit = 1; digit <= 9; ++digit) {
        auto* button = new wxButton(this, wxID_ANY, wxString::Format("%d", digit));
        button->SetMinSize(FromDIP(wxSize(32, 40)));
        button->SetToolTip(wxString::Format("Enter %d (or add it as a note in notes mode)", digit));
        button->Bind(wxEVT_BUTTON, [this, digit](wxCommandEvent&) {
            controller_.inputDigit(digit);
            notifyChanged();
            focusBoard();
        });
        digitButtons_[static_cast<std::size_t>(digit - 1)] = button;
        pad_->Add(button, wxSizerFlags(1).Expand());
    }
    controls->Add(pad_, wxSizerFlags().Expand().Border(wxBOTTOM, spacing));

    // Actions.
    auto* actions = new wxWrapSizer(wxHORIZONTAL);
    const auto addAction = [&](wxButton*& slot, const wxString& label, const wxString& tip, auto handler) {
        slot = new wxButton(this, wxID_ANY, label);
        slot->SetToolTip(tip);
        slot->Bind(wxEVT_BUTTON, [this, handler](wxCommandEvent&) {
            handler();
            notifyChanged();
            focusBoard();
        });
        actions->Add(slot, wxSizerFlags().Border(wxRIGHT | wxBOTTOM, FromDIP(6)));
    };
    notesButton_ = new wxToggleButton(this, wxID_ANY, "Notes");
    notesButton_->SetToolTip("Notes mode (N): digits add or remove pencil marks");
    notesButton_->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent& event) {
        controller_.setNotesMode(event.IsChecked());
        notifyChanged();
        focusBoard();
    });
    actions->Add(notesButton_, wxSizerFlags().Border(wxRIGHT | wxBOTTOM, FromDIP(6)));
    addAction(eraseButton_, "Erase", "Clear the selected cell (Backspace or Delete)",
              [this] { controller_.eraseSelected(); });
    addAction(undoButton_, "Undo", "Undo the last change", [this] { controller_.undo(); });
    addAction(redoButton_, "Redo", "Redo the change you undid", [this] { controller_.redo(); });
    addAction(pauseButton_, "Pause", "Pause or resume the game", [this] {
        if (controller_.game() && controller_.game()->status == GameStatus::Paused) {
            controller_.resume();
        } else {
            controller_.pause();
        }
    });
    controls->Add(actions, wxSizerFlags().Expand());

    auto* assists = new wxWrapSizer(wxHORIZONTAL);
    const auto addAssist = [&](wxButton*& slot, const wxString& label, const wxString& tip, auto handler) {
        slot = new wxButton(this, wxID_ANY, label);
        slot->SetToolTip(tip);
        slot->Bind(wxEVT_BUTTON, [this, handler](wxCommandEvent&) {
            (this->*handler)();
            focusBoard();
        });
        assists->Add(slot, wxSizerFlags().Border(wxRIGHT | wxBOTTOM, FromDIP(6)));
    };
    addAssist(hintButton_, "Hint", "Show the next logical step (H); press again to apply it", &GamePanel::hint);
    addAssist(revealButton_, "Reveal", "Fill the selected cell with its solution digit", &GamePanel::revealValue);
    addAssist(fillNotesButton_, "Fill Notes", "Fill every empty cell's notes with its possible digits",
              &GamePanel::fillNotes);
    controls->Add(assists, wxSizerFlags().Expand());

    hintLabel_ = new wxStaticText(this, wxID_ANY, "");
    controls->Add(hintLabel_, wxSizerFlags().Expand().Border(wxTOP, spacing / 2));

    body_->Add(controls, wxSizerFlags().Expand().Border(wxALL, spacing));
}

void GamePanel::hint() {
    const auto result = controller_.requestHint();
    notifyChanged();  // clears any old message through the frame, then redraws
    if (result == GameController::HintResult::Unavailable && controller_.game() &&
        controller_.game()->status == GameStatus::Active) {
        hintMessage_ = "No logical hint is available here. Use Reveal to fill the selected cell.";
        updateFromGame();
    }
}

void GamePanel::revealValue() {
    controller_.revealSelected();
    notifyChanged();
}

void GamePanel::fillNotes() {
    controller_.fillCandidates();
    notifyChanged();
}

void GamePanel::setTimerVisible(bool visible) {
    timeLabel_->Show(visible);
    Layout();
}

void GamePanel::setPalette(const Palette& palette, bool forceSurfaces) {
    board_->setPalette(palette);
    SetBackgroundColour(forceSurfaces ? palette.windowBackground : wxNullColour);
    for (wxStaticText* label : { title_, timeLabel_, mistakesLabel_, hintsLabel_, statusLabel_, hintLabel_ }) {
        label->SetForegroundColour(forceSurfaces ? palette.text : wxNullColour);
    }
    Refresh();
}

void GamePanel::setSelectedDifficulty(Difficulty difficulty) {
    difficulty_->SetSelection(static_cast<int>(difficulty));
}

void GamePanel::onSize(wxSizeEvent& event) {
    const bool wide = GetClientSize().x >= FromDIP(kSideBySideMinWidthDip);
    const int orientation = wide ? wxHORIZONTAL : wxVERTICAL;
    if (wide != wide_) {  // compact controls below the board: status in a row, number pad in one row
        wide_ = wide;
        info_->SetOrientation(wide ? wxVERTICAL : wxHORIZONTAL);
        pad_->SetCols(wide ? 3 : 9);
        pad_->SetRows(wide ? 3 : 1);
    }
    title_->Show(wide);  // below the breakpoint the header buttons need the room
    if (body_->GetOrientation() != orientation) {
        body_->SetOrientation(orientation);
    }
    event.Skip();  // let the sizer lay the children out
}

void GamePanel::notifyChanged() {
    updateFromGame();
    wxCommandEvent event(EVT_GAME_CHANGED, GetId());
    event.SetEventObject(this);
    ProcessWindowEvent(event);
}

Difficulty GamePanel::selectedDifficulty() const {
    return static_cast<Difficulty>(difficulty_->GetSelection());
}

void GamePanel::focusBoard() {
    board_->SetFocus();
}

void GamePanel::setGenerating(bool generating) {
    generating_ = generating;
    board_->setPlaceholder(generating ? "Generating…" : "");
    updateFromGame();
}

void GamePanel::updateTimer() {
    timeLabel_->SetLabel(text(formatElapsed(controller_.elapsed())));
}

void GamePanel::updateFromGame() {
    const auto& game = controller_.game();
    const bool active = game && game->status == GameStatus::Active;
    const bool paused = game && game->status == GameStatus::Paused;

    updateTimer();
    mistakesLabel_->SetLabel(wxString::Format("Mistakes: %d", game ? game->mistakes : 0));
    hintsLabel_->SetLabel(wxString::Format("Hints: %d", game ? game->hints : 0));

    wxString status;
    if (generating_) {
        status = "Generating a new puzzle…";
    } else if (paused) {
        status = "Paused";
    } else if (game && game->status == GameStatus::Completed) {
        status = "Completed";
    } else if (game && game->status == GameStatus::Failed) {
        status = "Failed: mistake limit reached";
    }
    statusLabel_->SetLabel(status);

    for (wxButton* button : digitButtons_) {
        button->Enable(active);
    }
    notesButton_->Enable(active);
    notesButton_->SetValue(controller_.notesMode());
    eraseButton_->Enable(active);
    undoButton_->Enable(controller_.canUndo());
    redoButton_->Enable(controller_.canRedo());
    pauseButton_->Enable(active || paused);
    hintButton_->Enable(active);
    hintButton_->SetLabel(controller_.activeHint() ? "Apply Hint" : "Hint");
    const std::optional<int>& selected = game ? game->selected : std::optional<int>{};
    revealButton_->Enable(active && selected && !controller_.isClue(*selected) &&
                          (controller_.valueAt(*selected) == 0 || controller_.isIncorrect(*selected)));
    fillNotesButton_->Enable(active);

    wxString hintText = hintMessage_;
    if (const auto& hint = controller_.activeHint()) {
        hintText = text(std::string(techniqueName(hint->technique)) + ": " + describe(*hint));
    }
    hintLabel_->SetLabel(hintText);
    hintLabel_->Wrap(FromDIP(wide_ ? 260 : 380));
    pauseButton_->SetLabel(paused ? "Resume" : "Pause");

    board_->Refresh();
    Layout();
}

bool GamePanel::handleKey(wxKeyEvent& event) {
    if (!controller_.hasGame() || event.HasAnyModifiers()) {
        return false;
    }
    // Controls that use these keys themselves keep them (arrow keys in the dropdown, for example).
    const wxWindow* focus = wxWindow::FindFocus();
    if (focus != nullptr && (wxDynamicCast(focus, wxChoice) != nullptr ||
                             wxDynamicCast(focus, wxComboBox) != nullptr ||
                             wxDynamicCast(focus, wxTextCtrl) != nullptr)) {
        return false;
    }

    const int key = event.GetKeyCode();
    int digit = 0;
    if (key >= '1' && key <= '9') {
        digit = key - '0';
    } else if (key >= WXK_NUMPAD1 && key <= WXK_NUMPAD9) {
        digit = key - WXK_NUMPAD0;
    }

    if (digit != 0) {
        controller_.inputDigit(digit);
    } else if (key == WXK_UP) {
        controller_.moveSelection(-1, 0);
    } else if (key == WXK_DOWN) {
        controller_.moveSelection(1, 0);
    } else if (key == WXK_LEFT) {
        controller_.moveSelection(0, -1);
    } else if (key == WXK_RIGHT) {
        controller_.moveSelection(0, 1);
    } else if (key == WXK_BACK || key == WXK_DELETE) {
        controller_.eraseSelected();
    } else if (key == 'H') {
        hint();
        return true;
    } else if (key == 'N') {  // wx reports letters as upper case
        controller_.toggleNotesMode();
    } else if ((key == WXK_SPACE || key == WXK_RETURN) && focus == board_ &&
               controller_.game()->status == GameStatus::Paused) {
        controller_.resume();
    } else {
        return false;
    }
    notifyChanged();
    return true;
}

}  // namespace sudoku::ui
