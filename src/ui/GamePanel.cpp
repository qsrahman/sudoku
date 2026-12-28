#include "ui/GamePanel.h"

#include <algorithm>
#include <functional>

#include <string>

#include <wx/bmpbndl.h>
#include <wx/bmpbuttn.h>
#include <wx/button.h>
#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>

#include "game/TimeFormat.h"
#include "ui/DifficultyLabels.h"
#include "ui/GameEvents.h"

namespace sudoku::ui {

wxDEFINE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

namespace {

// Below this client width the controls move under the board instead of beside it.
constexpr int kStackedControlsHeightDip = 288;  // the controls' height when they sit below the board (no hint shown)
constexpr int kColumnWidthDip = 276;
constexpr int kSpacingDip = 12;
constexpr int kGapDip = 8;
// macOS only fits a bitmap inside a button's bezel from about this size up.
constexpr int kIconDip = 20;

// SVG icon bodies: 24x24, stroked.
constexpr const char* kStatsIcon = "<path d='M5 20v-8 M12 20V4 M19 20v-12'/>";
constexpr const char* kSettingsIcon =  // a gear
    "<path d='M19.3 10.3 L21.9 10.6 L21.9 13.4 L19.3 13.7 L18.4 16.0 L20.0 18.0 L18.0 20.0 L16.0 18.4 L13.7 19"
    ".3 L13.4 21.9 L10.6 21.9 L10.3 19.3 L8.0 18.4 L6.0 20.0 L4.0 18.0 L5.6 16.0 L4.7 13.7 L2.1 13.4 "
    "L2.1 10.6 L4.7 10.3 L5.6 8.0 L4.0 6.0 L6.0 4.0 L8.0 5.6 L10.3 4.7 L10.6 2.1 L13.4 2.1 L13.7 4.7 "
    "L16.0 5.6 L18.0 4.0 L20.0 6.0 L18.4 8.0z'/><circle cx='12' cy='12' r='3'/>";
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

wxBitmapBundle icon(const char* body, const wxColour& colour, const wxWindow& window, bool filled = false) {
    const std::string hex = colour.GetAsString(wxC2S_HTML_SYNTAX).ToStdString();
    const std::string svg =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='" + (filled ? hex : "none") +
        "' stroke='" + hex +
        "' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>" + body + "</svg>";
    return wxBitmapBundle::FromSVG(svg.c_str(), window.FromDIP(wxSize(kIconDip, kIconDip)));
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
    applyButtonColours();
    SetSizer(body_);
    Bind(wxEVT_SIZE, &GamePanel::onSize, this);
    updateFromGame();
}

void GamePanel::buildControls() {
    controls_ = new wxBoxSizer(wxVERTICAL);
    buildHeader();
    buildClock();
    buildNumberPad();
    buildActions();
    buildNewGameAndNote();
    controls_->SetMinSize(FromDIP(wxSize(kColumnWidthDip, -1)));
    body_->Add(controls_, wxSizerFlags().Expand().Border(wxALL, FromDIP(kSpacingDip)));
}

// Runs the action, then (unless the action reports its own change) redraws through the frame, and returns the
// keyboard to the board.
void GamePanel::bindAction(wxWindow* button, std::function<void()> action, const wxEventTypeTag<wxCommandEvent>& type,
                           bool notify) {
    button->Bind(type, [this, action = std::move(action), notify](wxCommandEvent&) {
        action();
        if (notify) {
            notifyChanged();
        }
        focusBoard();
    });
}

wxBitmapButton* GamePanel::makeIconButton(const wxString& tip) {
    // The bitmap is set by applyButtonColours.
    auto* button = new wxBitmapButton();
    button->Create(this, wxID_ANY, wxBitmapBundle());
    button->SetToolTip(tip);
    button->SetMinSize(FromDIP(wxSize(40, 36)));
    return button;
}

// Difficulty of the next game, statistics and settings.
void GamePanel::buildHeader() {
    top_ = new wxBoxSizer(wxHORIZONTAL);
    difficultyChoice_ = new wxChoice(this, wxID_ANY);
    difficultyChoice_->Append(difficultyLabels());
    difficultyChoice_->SetSelection(0);
    difficultyChoice_->SetToolTip("Difficulty of the next game");
    top_->Add(difficultyChoice_, wxSizerFlags().CenterVertical());
    top_->AddStretchSpacer(1);
    statsButton_ = makeIconButton("Show your statistics");
    settingsButton_ = makeIconButton("Open settings");
    for (wxBitmapButton* button : { statsButton_, settingsButton_ }) {
        top_->Add(button, wxSizerFlags().CenterVertical().Border(wxLEFT, FromDIP(kGapDip)));
    }
    statsButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(ID_SHOW_STATISTICS); });
    settingsButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(wxID_PREFERENCES); });
    controls_->Add(top_, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(kSpacingDip)));
}

// Time, counters and status, with pause beside them.
void GamePanel::buildClock() {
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
    pauseButton_ = makeIconButton("Pause or resume the game");
    bindAction(pauseButton_, [this] { controller_.togglePause(); }, wxEVT_BUTTON);
    clock->Add(pauseButton_, wxSizerFlags().CenterVertical());
    controls_->Add(clock, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(kSpacingDip)));
}

// The labels (digit and how many are left) are set by updateDigitLabels.
void GamePanel::buildNumberPad() {
    const int gap = FromDIP(kGapDip);
    pad_ = new wxGridSizer(3, 3, gap, gap);
    for (int digit = 1; digit <= 9; ++digit) {
        auto* button = new wxButton(this, wxID_ANY, wxString::Format("%d\n", digit));
        button->SetMinSize(FromDIP(wxSize(36, 52)));
        bindAction(button, [this, digit] { controller_.pressDigit(digit); }, wxEVT_BUTTON);
        digitButtons_[sz(digit - 1)] = button;
        pad_->Add(button, wxSizerFlags().Expand());
    }
    // Extra room below, to set the digit keys apart from the actions.
    controls_->Add(pad_, wxSizerFlags().Expand().Border(wxBOTTOM, 2 * FromDIP(kSpacingDip)));
}

void GamePanel::buildActions() {
    const int gap = FromDIP(kGapDip);
    auto* tools = new wxBoxSizer(wxVERTICAL);
    auto* primary = new wxGridSizer(1, 4, 0, gap);
    // Columns as wide as their labels need: "Fill notes" does not fit an equal share.
    auto* secondary = new wxFlexGridSizer(1, 4, 0, gap);
    for (std::size_t column = 0; column < 4; ++column) {
        secondary->AddGrowableCol(column);
    }
    const auto add = [this](wxGridSizer* row, auto* button, const wxString& tip, int width) {
        button->SetToolTip(tip);
        button->SetMinSize(FromDIP(wxSize(width, -1)));
        row->Add(button, wxSizerFlags().Expand());
        return button;
    };
    undoButton_ = add(primary, new wxButton(this, wxID_ANY, "Undo"), "Undo the last change", 44);
    eraseButton_ = add(primary, new wxButton(this, wxID_ANY, "Erase"),
                       "Clear the selected cell (Backspace or Delete)", 44);
    notesButton_ = add(primary, new wxToggleButton(this, wxID_ANY, "Notes"),
                       "Notes mode (N): digits add or remove pencil marks", 44);
    hintButton_ = add(primary, new wxButton(this, wxID_ANY, "Hint"),
                      "Show the next logical step (H); press again to apply it", 44);
    redoButton_ = add(secondary, new wxButton(this, wxID_ANY, "Redo"), "Redo the change you undid", 56);
    fillNotesButton_ = add(secondary, new wxButton(this, wxID_ANY, "Fill notes"),
                           "Fill every empty cell's notes with its possible digits", 84);
    revealButton_ = add(secondary, new wxButton(this, wxID_ANY, "Reveal"),
                        "Fill the selected cell with its solution digit", 56);
    lockButton_ = add(secondary, new wxToggleButton(this, wxID_ANY, "Lock"),
                      "Lock a digit (L): pick it, then click cells to enter it", 56);
    bindAction(undoButton_, [this] { controller_.undo(); }, wxEVT_BUTTON);
    bindAction(lockButton_, [this] { controller_.toggleDigitLock(); }, wxEVT_TOGGLEBUTTON);
    bindAction(eraseButton_, [this] { controller_.eraseSelected(); }, wxEVT_BUTTON);
    bindAction(notesButton_, [this] { controller_.toggleNotesMode(); }, wxEVT_TOGGLEBUTTON);
    bindAction(redoButton_, [this] { controller_.redo(); }, wxEVT_BUTTON);
    // These report their own change.
    bindAction(hintButton_, [this] { hint(); }, wxEVT_BUTTON, false);
    bindAction(fillNotesButton_, [this] { fillNotes(); }, wxEVT_BUTTON, false);
    bindAction(revealButton_, [this] { revealValue(); }, wxEVT_BUTTON, false);
    tools->Add(primary, wxSizerFlags(4).Expand());
    tools->Add(secondary, wxSizerFlags(4).Expand().Border(wxTOP, gap));
    controls_->Add(tools, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(kSpacingDip)));
}

// "New game", and the line below it that says what the shown hint or the current mode does.
void GamePanel::buildNewGameAndNote() {
    newGameButton_ = new wxButton(this, wxID_ANY, "New game");
    newGameButton_->SetToolTip("Start a new game at the selected difficulty");
    newGameButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxCommandEvent event(EVT_NEW_GAME_REQUESTED, GetId());
        event.SetEventObject(this);
        event.SetInt(static_cast<int>(selectedDifficulty()));
        ProcessWindowEvent(event);
    });
    controls_->Add(newGameButton_, wxSizerFlags().Expand());

    noteLabel_ = new wxStaticText(this, wxID_ANY, "");
    controls_->Add(noteLabel_, wxSizerFlags().Expand().Border(wxTOP, FromDIP(kGapDip)));
}

void GamePanel::applyButtonColours() {
    const auto setIcon = [this](wxAnyButton* button, const char* body) {
        button->SetBitmap(icon(body, palette_.controlText, *this), wxTOP);
    };
    setIcon(statsButton_, kStatsIcon);
    setIcon(settingsButton_, kSettingsIcon);
    setIcon(undoButton_, kUndoIcon);
    setIcon(eraseButton_, kEraseIcon);
    setIcon(hintButton_, kHintIcon);
    icons_ = { icon(kPauseIcon, palette_.controlText, *this), icon(kPlayIcon, palette_.controlText, *this),
               icon(kNotesIcon, palette_.controlText, *this),
               icon(kNotesIcon, palette_.controlText, *this, true) };
    updateStateIcons(true);
    updateDigitLabels();
}

// A filled pencil while notes mode is on: the toggle's own look is only grey when the window is inactive.
void GamePanel::updateStateIcons(bool force) {
    const bool paused = controller_.game() && controller_.game()->status == GameStatus::Paused;
    if (force || paused != showsPlay_) {
        showsPlay_ = paused;
        pauseButton_->SetBitmap(paused ? icons_.play : icons_.pause, wxTOP);
    }
    const bool notesOn = notesButton_->GetValue();
    if (force || notesOn != showsNotesOn_) {
        showsNotesOn_ = notesOn;
        notesButton_->SetBitmap(notesOn ? icons_.notesOn : icons_.notes, wxTOP);
    }
}

void GamePanel::updateDigitLabels() {
    const CandidateMask playable = controller_.playableDigits();
    for (int digit = 1; digit <= 9; ++digit) {
        wxButton* button = digitButtons_[sz(digit - 1)];
        const int left = controller_.game() ? controller_.remaining(digit) : 9;
        const bool locked = controller_.lockedDigit() == digit;
        // Dimmed, but still usable: all nine are placed, or the selected cell's units already hold it.
        const bool dimmed = left == 0 || (!controller_.digitLock() && (playable & digitMask(digit)) == 0);
        // A disabled button greys its own text, but not a colour given in the markup.
        const wxString colour =
            button->IsThisEnabled()
                ? " foreground='" +
                      (dimmed ? palette_.dimmedDigit : palette_.accent).GetAsString(wxC2S_HTML_SYNTAX) + "'"
                : wxString();
        // Below the board a key is too narrow for more than the count.
        wxString caption = left == 0 ? wxString::FromUTF8("\xE2\x9C\x93")
                                     : wxString::Format("%d%s", left, wide_ ? " left" : "");
        if (locked && left > 0) {  // the underline still marks a finished digit as locked
            caption = wide_ ? wxString("locked") : wxString::FromUTF8("\xE2\x97\x8F");
        }
        const wxString tip = wxString::Format(controller_.digitLock()
                                                  ? "Pick %d, then click cells (right-click for a note)"
                                                  : "Enter %d (or add it as a note in notes mode)",
                                              digit);
        if (button->GetToolTipText() != tip) {
            button->SetToolTip(tip);
        }
        button->SetLabelMarkup(wxString::Format("<span size='x-large'%s>%s%d%s</span>\n<span size='small'>%s</span>",
                                                colour, locked ? "<u>" : "", digit, locked ? "</u>" : "",
                                                caption));
    }
}

// The header buttons take the same path as their menu items.
void GamePanel::sendMenuCommand(int id) {
    wxCommandEvent event(wxEVT_MENU, id);
    event.SetEventObject(this);
    GetParent()->GetEventHandler()->ProcessEvent(event);
}

void GamePanel::hint() {
    const auto result = controller_.requestHint();
    notifyChanged();  // the frame clears any old message and redraws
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
    palette_ = palette;
    board_->setPalette(palette);
    SetBackgroundColour(palette.windowBackground);
    applyButtonColours();
    timeLabel_->SetForegroundColour(palette.text);
    statusLabel_->SetForegroundColour(palette.text);
    countersLabel_->SetForegroundColour(palette.mutedText);
    noteLabel_->SetForegroundColour(palette.mutedText);
    Refresh();
}

Difficulty GamePanel::selectedDifficulty() const {
    return static_cast<Difficulty>(difficultyChoice_->GetSelection());
}

void GamePanel::setSelectedDifficulty(Difficulty difficulty) {
    difficultyChoice_->SetSelection(static_cast<int>(difficulty));
}

void GamePanel::onSize(wxSizeEvent& event) {
    // Whichever arrangement leaves the board larger; each side is the square the board can get.
    const wxSize size = GetClientSize();
    const int border = 2 * FromDIP(kSpacingDip);
    const int sideBySide = std::min(size.x - FromDIP(kColumnWidthDip) - 2 * border, size.y - border);
    const int stacked = std::min(size.x - border, size.y - FromDIP(kStackedControlsHeightDip) - 2 * border);
    const bool wide = sideBySide >= stacked;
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

    updateDigitLabels();
    // Below the board there is less height to spare.
    controls_->GetItem(pad_)->SetBorder(FromDIP(wide ? 2 * kSpacingDip : kSpacingDip));

    // "New game" moves up beside the difficulty, leaving the height to the board.
    controls_->Detach(newGameButton_) || top_->Detach(newGameButton_);
    if (wide) {
        controls_->Insert(controls_->GetItemCount() - 1, newGameButton_, wxSizerFlags().Expand());
    } else {
        top_->Insert(2, newGameButton_, wxSizerFlags(1).CenterVertical().Border(wxLEFT, FromDIP(kGapDip)));
    }
    top_->GetItem(static_cast<std::size_t>(1))->SetProportion(wide ? 1 : 0);
    controls_->SetMinSize(FromDIP(wxSize(wide ? kColumnWidthDip : -1, -1)));
}

// The frame answers by refreshing every view (updateFromGame included) and saving.
void GamePanel::notifyChanged() {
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
    } else if (game && game->status == GameStatus::Completed) {
        status = "Completed";
    } else if (game && game->status == GameStatus::Failed) {
        status = "Failed: mistake limit reached";
    }
    statusLabel_->SetLabel(status);
    statusLabel_->Show(!status.empty());

    for (wxButton* button : digitButtons_) {
        button->Enable(active);
    }
    updateDigitLabels();
    notesButton_->Enable(active);
    const bool notes = active && controller_.notesMode();
    notesButton_->SetValue(notes);
    lockButton_->Enable(active);
    lockButton_->SetValue(active && controller_.digitLock());
    eraseButton_->Enable(active);
    undoButton_->Enable(controller_.canUndo());
    redoButton_->Enable(controller_.canRedo());
    pauseButton_->Enable(active || paused);
    updateStateIcons();
    pauseButton_->SetToolTip(paused ? "Resume the game" : "Pause the game");
    hintButton_->Enable(active);
    hintButton_->SetLabel(controller_.activeHint() ? "Apply" : "Hint");
    revealButton_->Enable(controller_.canReveal());
    fillNotesButton_->Enable(active);

    // Nothing about cells while the board is hidden or finished.
    wxString note;
    if (active) {
        note = hintMessage_;
        if (const auto& hint = controller_.activeHint()) {
            note = text(std::string(techniqueName(hint->technique)) + ": " + describe(*hint));
        } else if (note.empty() && controller_.digitLock()) {
            note = wxString::FromUTF8(controller_.notesMode()
                                          ? "Digit lock and notes on \xC2\xB7 pick a digit, then click cells"
                                          : "Digit lock on \xC2\xB7 pick a digit, then click cells (L)");
        } else if (note.empty() && controller_.notesMode()) {
            note = wxString::FromUTF8("Notes on \xC2\xB7 digits add pencil marks (N)");
        }
    }
    noteLabel_->SetLabel(note);
    noteLabel_->Wrap(FromDIP(wide_ ? kColumnWidthDip : 390));
    noteLabel_->Show(!note.empty());  // a hidden label takes no space, so no blank strip under the buttons

    board_->Refresh();
    Layout();
}

bool GamePanel::handleKey(wxKeyEvent& event) {
    if (!controller_.hasGame() || event.HasAnyModifiers()) {
        return false;
    }
    // Controls that use these keys themselves keep them.
    const wxWindow* focus = wxWindow::FindFocus();
    if (focus == difficultyChoice_) {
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
        controller_.pressDigit(digit);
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
    } else if (key == 'L') {
        controller_.toggleDigitLock();
    } else if ((key == WXK_SPACE || key == WXK_RETURN) && focus == board_ &&
               controller_.game()->status == GameStatus::Paused) {
        controller_.resume();
    } else if ((key == WXK_SPACE || key == WXK_RETURN) && focus == board_ && controller_.lockedDigit() != 0 &&
               controller_.game()->selected) {
        controller_.activateCell(*controller_.game()->selected);
    } else {
        return false;
    }
    notifyChanged();
    return true;
}

}  // namespace sudoku::ui
