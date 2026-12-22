#include "ui/GamePanel.h"

#include <optional>
#include <string>

#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include "game/TimeFormat.h"
#include "ui/GameEvents.h"

namespace sudoku::ui {

wxDEFINE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

namespace {

// Below this client width the controls move under the board instead of beside it.
constexpr int kSideBySideMinWidthDip = 700;
constexpr int kColumnWidthDip = 276;
constexpr int kSpacingDip = 12;
constexpr int kGapDip = 8;
constexpr int kFirstDifficultyId = wxID_HIGHEST + 200;

// Icon bodies for FlatButton: 24x24, stroked.
constexpr const char* kStatsIcon = "<path d='M5 20v-8 M12 20V4 M19 20v-12'/>";
constexpr const char* kSettingsIcon =
    "<circle cx='12' cy='12' r='3'/><path d='M12 2v3 M12 19v3 M2 12h3 M19 12h3 M5 5l2 2 M17 17l2 2 M19 5l-2 2 "
    "M7 17l-2 2'/>";
constexpr const char* kPauseIcon = "<path d='M8 5v14 M16 5v14'/>";
constexpr const char* kPlayIcon = "<path d='M7 4l12 8-12 8z'/>";
constexpr const char* kUndoIcon = "<path d='M9 14L4 9l5-5 M4 9h10a6 6 0 0 1 0 12h-3'/>";
constexpr const char* kEraseIcon = "<path d='M4 15l9-9 6 6-7 7H8z M10 9l6 6 M12 19h8'/>";
constexpr const char* kNotesIcon = "<path d='M4 20l1-4L16 5l3 3L8 19z M14 7l3 3'/>";
constexpr const char* kHintIcon =
    "<path d='M9 18h6 M10 21h4 M12 3a6 6 0 0 0-4 10c1 1 1 2 1 2h6s0-1 1-2a6 6 0 0 0-4-10z'/>";

wxString text(const std::string& utf8) {
    return wxString::FromUTF8(utf8);
}

wxString plural(int count, const char* noun) {
    return wxString::Format("%d %s%s", count, noun, count == 1 ? "" : "s");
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
    body_ = new wxBoxSizer(wxHORIZONTAL);
    board_ = new SudokuBoardPanel(this, controller_);
    wxSizerItem* boardItem = body_->Add(board_, 1, wxSHAPED | wxALIGN_CENTER | wxALL, spacing);
    boardItem->SetRatio(1.0f);  // keep the board square
    buildControls();
    setSelectedDifficulty(difficulty_);
    SetSizer(body_);
    Bind(wxEVT_SIZE, &GamePanel::onSize, this);
    updateFromGame();
}

FlatButton* GamePanel::addButton(const wxString& label, const wxString& tip, FlatButton::Kind kind,
                                 std::string icon) {
    auto* button = new FlatButton(this, label, kind, std::move(icon));
    button->SetToolTip(tip);
    buttons_.push_back(button);
    return button;
}

void GamePanel::buildControls() {
    const int spacing = FromDIP(kSpacingDip);
    const int gap = FromDIP(kGapDip);
    controls_ = new wxBoxSizer(wxVERTICAL);
    // Runs the action, redraws through the frame, and returns the keyboard to the board.
    const auto act = [this](FlatButton* button, auto action) {
        button->Bind(wxEVT_BUTTON, [this, action](wxCommandEvent&) {
            action();
            notifyChanged();
            focusBoard();
        });
    };

    // Difficulty of the next game, statistics and settings.
    top_ = new wxBoxSizer(wxHORIZONTAL);
    difficultyButton_ = addButton("", "Difficulty of the next game", FlatButton::Kind::Card);
    difficultyButton_->SetMinSize(FromDIP(wxSize(112, 36)));
    difficultyButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { chooseDifficulty(); });
    top_->Add(difficultyButton_, wxSizerFlags().CenterVertical());
    top_->AddStretchSpacer(1);
    auto* stats = addButton("Statistics", "Show your statistics", FlatButton::Kind::Card, kStatsIcon);
    auto* settings = addButton("Settings", "Open settings", FlatButton::Kind::Card, kSettingsIcon);
    for (FlatButton* button : { stats, settings }) {
        button->setIconOnly();
        button->SetMinSize(FromDIP(wxSize(36, 36)));
        top_->Add(button, wxSizerFlags().Border(wxLEFT, gap));
    }
    stats->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(ID_SHOW_STATISTICS); });
    settings->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(wxID_PREFERENCES); });
    controls_->Add(top_, wxSizerFlags().Expand().Border(wxBOTTOM, spacing));

    // Time, counters and status, with pause beside them.
    auto* clock = new wxBoxSizer(wxHORIZONTAL);
    auto* info = new wxBoxSizer(wxVERTICAL);
    timeLabel_ = new wxStaticText(this, wxID_ANY, "0:00");
    timeLabel_->SetFont(scaledFont(timeLabel_->GetFont(), 2.6, wxFONTWEIGHT_BOLD));
    timeLabel_->SetToolTip("Elapsed time");
    timeLabel_->SetName("Elapsed time");
    countersLabel_ = new wxStaticText(this, wxID_ANY, "");
    countersLabel_->SetToolTip("Wrong entries are counted even when they are not highlighted");
    statusLabel_ = new wxStaticText(this, wxID_ANY, "");
    statusLabel_->SetFont(scaledFont(statusLabel_->GetFont(), 1.0, wxFONTWEIGHT_BOLD));
    info->Add(timeLabel_);
    info->Add(countersLabel_);
    info->Add(statusLabel_);
    clock->Add(info, wxSizerFlags(1).CenterVertical());
    pauseButton_ = addButton("Pause", "Pause or resume the game", FlatButton::Kind::Muted, kPauseIcon);
    pauseButton_->setIconOnly();
    pauseButton_->SetMinSize(FromDIP(wxSize(44, 44)));
    act(pauseButton_, [this] {
        if (controller_.game() && controller_.game()->status == GameStatus::Paused) {
            controller_.resume();
        } else {
            controller_.pause();
        }
    });
    clock->Add(pauseButton_, wxSizerFlags().CenterVertical());
    controls_->Add(clock, wxSizerFlags().Expand().Border(wxBOTTOM, spacing));

    // Number pad.
    pad_ = new wxGridSizer(3, 3, gap, gap);
    for (int digit = 1; digit <= 9; ++digit) {
        auto* button = addButton(wxString::Format("%d", digit),
                                 wxString::Format("Enter %d (or add it as a note in notes mode)", digit),
                                 FlatButton::Kind::Card);
        button->SetMinSize(FromDIP(wxSize(36, 52)));
        act(button, [this, digit] { controller_.inputDigit(digit); });
        digitButtons_[static_cast<std::size_t>(digit - 1)] = button;
        pad_->Add(button, wxSizerFlags().Expand());
    }
    controls_->Add(pad_, wxSizerFlags().Expand().Border(wxBOTTOM, spacing));

    // Actions.
    tools_ = new wxBoxSizer(wxVERTICAL);
    auto* primary = new wxGridSizer(1, 4, 0, gap);
    auto* secondary = new wxGridSizer(1, 3, 0, gap);
    const auto addTool = [&](wxGridSizer* row, const wxString& label, const wxString& tip, const char* icon) {
        auto* button = addButton(label, tip, FlatButton::Kind::Muted, icon);
        button->SetMinSize(FromDIP(wxSize(44, icon[0] != '\0' ? 52 : 36)));
        row->Add(button, wxSizerFlags().Expand());
        return button;
    };
    undoButton_ = addTool(primary, "Undo", "Undo the last change", kUndoIcon);
    eraseButton_ = addTool(primary, "Erase", "Clear the selected cell (Backspace or Delete)", kEraseIcon);
    notesButton_ = addTool(primary, "Notes", "Notes mode (N): digits add or remove pencil marks", kNotesIcon);
    hintButton_ = addTool(primary, "Hint", "Show the next logical step (H); press again to apply it", kHintIcon);
    redoButton_ = addTool(secondary, "Redo", "Redo the change you undid", "");
    fillNotesButton_ = addTool(secondary, "Fill notes", "Fill every empty cell's notes with its possible digits", "");
    revealButton_ = addTool(secondary, "Reveal", "Fill the selected cell with its solution digit", "");
    act(undoButton_, [this] { controller_.undo(); });
    act(eraseButton_, [this] { controller_.eraseSelected(); });
    act(notesButton_, [this] { controller_.toggleNotesMode(); });
    act(redoButton_, [this] { controller_.redo(); });
    hintButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        hint();
        focusBoard();
    });
    fillNotesButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        fillNotes();
        focusBoard();
    });
    revealButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        revealValue();
        focusBoard();
    });
    tools_->Add(primary, wxSizerFlags(4).Expand());
    tools_->Add(secondary, wxSizerFlags(3).Expand().Border(wxTOP, gap));
    controls_->Add(tools_, wxSizerFlags().Expand().Border(wxBOTTOM, spacing));

    newGameButton_ = addButton("New game", "Start a new game at the selected difficulty", FlatButton::Kind::Primary);
    newGameButton_->SetMinSize(FromDIP(wxSize(120, 42)));
    newGameButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxCommandEvent event(EVT_NEW_GAME_REQUESTED, GetId());
        event.SetEventObject(this);
        event.SetInt(static_cast<int>(selectedDifficulty()));
        ProcessWindowEvent(event);
    });
    controls_->Add(newGameButton_, wxSizerFlags().Expand());

    noteLabel_ = new wxStaticText(this, wxID_ANY, "");
    controls_->Add(noteLabel_, wxSizerFlags().Expand().Border(wxTOP, gap));

    controls_->SetMinSize(FromDIP(wxSize(kColumnWidthDip, -1)));
    body_->Add(controls_, wxSizerFlags().Expand().Border(wxALL, spacing));
}

void GamePanel::chooseDifficulty() {
    wxMenu menu;
    for (int d = 0; d < kDifficultyCount; ++d) {
        menu.AppendRadioItem(kFirstDifficultyId + d,
                             text(std::string(difficultyName(static_cast<Difficulty>(d)))));
    }
    menu.Check(kFirstDifficultyId + static_cast<int>(difficulty_), true);
    const wxPoint below = difficultyButton_->GetPosition() + wxPoint(0, difficultyButton_->GetSize().y);
    const int chosen = GetPopupMenuSelectionFromUser(menu, below);
    if (chosen != wxID_NONE) {
        setSelectedDifficulty(static_cast<Difficulty>(chosen - kFirstDifficultyId));
    }
    focusBoard();
}

// The header buttons take the same path as their menu items.
void GamePanel::sendMenuCommand(int id) {
    wxCommandEvent event(wxEVT_MENU, id);
    event.SetEventObject(this);
    GetParent()->GetEventHandler()->ProcessEvent(event);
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

void GamePanel::setPalette(const Palette& palette) {
    board_->setPalette(palette);
    SetBackgroundColour(palette.windowBackground);
    for (FlatButton* button : buttons_) {
        button->setPalette(palette);
    }
    timeLabel_->SetForegroundColour(palette.text);
    statusLabel_->SetForegroundColour(palette.text);
    countersLabel_->SetForegroundColour(palette.mutedText);
    noteLabel_->SetForegroundColour(palette.mutedText);
    Refresh();
}

void GamePanel::setSelectedDifficulty(Difficulty difficulty) {
    difficulty_ = difficulty;
    difficultyButton_->SetLabel(text(std::string(difficultyName(difficulty))) +
                                wxString::FromUTF8("  \xE2\x96\xBE"));
}

void GamePanel::onSize(wxSizeEvent& event) {
    const bool wide = GetClientSize().x >= FromDIP(kSideBySideMinWidthDip);
    if (wide != wide_) {
        arrangeControls(wide);
    }
    event.Skip();  // let the sizer lay the children out
}

void GamePanel::arrangeControls(bool wide) {
    wide_ = wide;
    body_->SetOrientation(wide ? wxHORIZONTAL : wxVERTICAL);
    pad_->SetCols(wide ? 3 : 9);
    pad_->SetRows(wide ? 3 : 1);

    // The two rows of actions become one, so the longest label has to be shortened.
    tools_->SetOrientation(wide ? wxVERTICAL : wxHORIZONTAL);
    tools_->GetItem(static_cast<std::size_t>(1))->SetFlag(wxEXPAND | (wide ? wxTOP : wxLEFT));
    fillNotesButton_->SetLabel(wide ? "Fill notes" : "Fill");

    // "New game" moves up beside the difficulty, leaving the height to the board.
    controls_->Detach(newGameButton_) || top_->Detach(newGameButton_);
    if (wide) {
        controls_->Insert(controls_->GetItemCount() - 1, newGameButton_, wxSizerFlags().Expand());
    } else {
        top_->Insert(2, newGameButton_, wxSizerFlags(1).Border(wxLEFT, FromDIP(kGapDip)));
    }
    top_->GetItem(static_cast<std::size_t>(1))->SetProportion(wide ? 1 : 0);
    controls_->SetMinSize(FromDIP(wxSize(wide ? kColumnWidthDip : -1, -1)));
}

void GamePanel::notifyChanged() {
    updateFromGame();
    wxCommandEvent event(EVT_GAME_CHANGED, GetId());
    event.SetEventObject(this);
    ProcessWindowEvent(event);
}

void GamePanel::focusBoard() {
    board_->SetFocus();
}

void GamePanel::setGenerating(bool generating) {
    generating_ = generating;
    board_->setPlaceholder(generating ? wxString::FromUTF8("Generating\xE2\x80\xA6") : wxString());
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
    countersLabel_->SetLabel(plural(game ? game->mistakes : 0, "mistake") + wxString::FromUTF8(" \xC2\xB7 ") +
                             plural(game ? game->hints : 0, "hint"));

    wxString status;
    if (generating_) {
        status = wxString::FromUTF8("Generating a new puzzle\xE2\x80\xA6");
    } else if (paused) {
        status = "Paused";
    } else if (game && game->status == GameStatus::Completed) {
        status = "Completed";
    } else if (game && game->status == GameStatus::Failed) {
        status = "Failed: mistake limit reached";
    }
    statusLabel_->SetLabel(status);
    statusLabel_->Show(!status.empty());

    for (int digit = 1; digit <= 9; ++digit) {
        FlatButton* button = digitButtons_[static_cast<std::size_t>(digit - 1)];
        button->Enable(active);
        button->setCaption(wxString::Format("%d left", game ? controller_.remaining(digit) : 9));
    }
    notesButton_->Enable(active);
    notesButton_->setChecked(active && controller_.notesMode());
    eraseButton_->Enable(active);
    undoButton_->Enable(controller_.canUndo());
    redoButton_->Enable(controller_.canRedo());
    pauseButton_->Enable(active || paused);
    pauseButton_->SetLabel(paused ? "Resume" : "Pause");
    pauseButton_->setIcon(paused ? kPlayIcon : kPauseIcon);
    hintButton_->Enable(active);
    hintButton_->SetLabel(controller_.activeHint() ? "Apply" : "Hint");
    const std::optional<int>& selected = game ? game->selected : std::optional<int>{};
    revealButton_->Enable(active && selected && !controller_.isClue(*selected) &&
                          (controller_.valueAt(*selected) == 0 || controller_.isIncorrect(*selected)));
    fillNotesButton_->Enable(active);

    wxString note = hintMessage_;
    if (const auto& hint = controller_.activeHint()) {
        note = text(std::string(techniqueName(hint->technique)) + ": " + describe(*hint));
    } else if (note.empty() && active && controller_.notesMode()) {
        note = wxString::FromUTF8("Notes on \xC2\xB7 digits add pencil marks (N)");
    }
    noteLabel_->SetLabel(note);
    noteLabel_->Wrap(FromDIP(wide_ ? kColumnWidthDip : 390));

    board_->Refresh();
    Layout();
}

bool GamePanel::handleKey(wxKeyEvent& event) {
    if (!controller_.hasGame() || event.HasAnyModifiers()) {
        return false;
    }
    const wxWindow* focus = wxWindow::FindFocus();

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
