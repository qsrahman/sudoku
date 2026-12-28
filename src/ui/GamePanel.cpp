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
#include "ui/Icons.h"

namespace sudoku::ui {

wxDEFINE_EVENT(EVT_GAME_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_NEW_GAME_REQUESTED, wxCommandEvent);

namespace {

// Below this client width the controls move under the board instead of beside it.
constexpr int kStackedControlsHeightDip = 288;  // the controls' height when they sit below the board (no hint shown)
constexpr int kColumnWidthDip = 276;
constexpr int kSpacingDip = 12;
constexpr int kGapDip = 8;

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
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    difficultyChoice_ = new wxChoice(this, wxID_ANY);
    difficultyChoice_->Append(difficultyLabels());
    difficultyChoice_->SetSelection(0);
    difficultyChoice_->SetToolTip("Difficulty of the next game");
    top->Add(difficultyChoice_, wxSizerFlags().CenterVertical());
    headerSpacer_ = top->AddStretchSpacer(1);
    newGameBeside_ = new wxBoxSizer(wxHORIZONTAL);
    besideItem_ = top->Add(newGameBeside_, wxSizerFlags(0).CenterVertical());
    statsButton_ = makeIconButton("Show your statistics");
    settingsButton_ = makeIconButton("Open settings");
    for (wxBitmapButton* button : { statsButton_, settingsButton_ }) {
        top->Add(button, wxSizerFlags().CenterVertical().Border(wxLEFT, FromDIP(kGapDip)));
    }
    statsButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(ID_SHOW_STATISTICS); });
    settingsButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendMenuCommand(wxID_PREFERENCES); });
    controls_->Add(top, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(kSpacingDip)));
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
    newGameBelow_ = new wxBoxSizer(wxVERTICAL);
    newGameBelow_->Add(newGameButton_, wxSizerFlags().Expand());
    controls_->Add(newGameBelow_, wxSizerFlags().Expand());

    noteLabel_ = new wxStaticText(this, wxID_ANY, "");
    controls_->Add(noteLabel_, wxSizerFlags().Expand().Border(wxTOP, FromDIP(kGapDip)));
}

void GamePanel::applyButtonColours() {
    const auto setIcon = [this](wxAnyButton* button, Icon which) {
        button->SetBitmap(makeIcon(which, palette_.controlText, *this), wxTOP);
    };
    setIcon(statsButton_, Icon::Stats);
    setIcon(settingsButton_, Icon::Settings);
    setIcon(undoButton_, Icon::Undo);
    setIcon(eraseButton_, Icon::Erase);
    setIcon(hintButton_, Icon::Hint);
    const wxColour& colour = palette_.controlText;
    icons_ = { makeIcon(Icon::Pause, colour, *this), makeIcon(Icon::Play, colour, *this),
               makeIcon(Icon::Notes, colour, *this), makeIcon(Icon::Notes, colour, *this, true) };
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
    const bool lock = controller_.digitLock();
    const CandidateMask playable = controller_.playableDigits();
    const char* tipFormat = lock ? "Pick %d, then click cells (right-click for a note)"
                                 : "Enter %d (or add it as a note in notes mode)";
    for (int digit = 1; digit <= 9; ++digit) {
        wxButton* button = digitButtons_[sz(digit - 1)];
        const int left = controller_.game() ? controller_.remaining(digit) : 9;
        const bool locked = controller_.lockedDigit() == digit;
        // Dimmed, but still usable: all nine are placed, or the selected cell's units already hold it.
        const bool dimmed = left == 0 || (!lock && (playable & digitMask(digit)) == 0);
        // A disabled button greys its own text, but not a colour given in the markup.
        wxString colour;
        if (button->IsThisEnabled()) {
            const wxColour& ink = dimmed ? palette_.dimmedDigit : palette_.accent;
            colour = " foreground='" + ink.GetAsString(wxC2S_HTML_SYNTAX) + "'";
        }
        const wxString tip = wxString::Format(tipFormat, digit);
        if (button->GetToolTipText() != tip) {
            button->SetToolTip(tip);
        }
        button->SetLabelMarkup(wxString::Format("<span size='x-large'%s>%s%d%s</span>\n<span size='small'>%s</span>",
                                                colour, locked ? "<u>" : "", digit, locked ? "</u>" : "",
                                                digitCaption(left, locked)));
    }
}

// The small line under a digit: how many are left, a check once all are placed, or that it is the locked one.
// Below the board a key is too narrow for more than the count.
wxString GamePanel::digitCaption(int left, bool locked) const {
    if (locked && left > 0) {  // the underline still marks a finished digit as locked
        return wide_ ? wxString("locked") : wxString::FromUTF8("\xE2\x97\x8F");
    }
    if (left == 0) {
        return wxString::FromUTF8("\xE2\x9C\x93");
    }
    return wxString::Format("%d%s", left, wide_ ? " left" : "");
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
    wxBoxSizer* from = wide ? newGameBeside_ : newGameBelow_;
    from->Detach(newGameButton_);
    if (wide) {
        newGameBelow_->Add(newGameButton_, wxSizerFlags().Expand());
    } else {
        newGameBeside_->Add(newGameButton_, wxSizerFlags(1).CenterVertical().Border(wxLEFT, FromDIP(kGapDip)));
    }
    headerSpacer_->SetProportion(wide ? 1 : 0);
    besideItem_->SetProportion(wide ? 0 : 1);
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

    const wxString status = statusText();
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

    const wxString note = noteText();
    noteLabel_->SetLabel(note);
    noteLabel_->Wrap(FromDIP(wide_ ? kColumnWidthDip : 390));
    noteLabel_->Show(!note.empty());  // a hidden label takes no space, so no blank strip under the buttons

    board_->Refresh();
    Layout();
}

wxString GamePanel::statusText() const {
    const auto& game = controller_.game();
    if (generating_) {
        return wxString::FromUTF8("Generating a new puzzle\xE2\x80\xA6");
    }
    if (game && game->status == GameStatus::Completed) {
        return "Completed";
    }
    if (game && game->status == GameStatus::Failed) {
        return "Failed: mistake limit reached";
    }
    return {};
}

// The shown hint, else what the current mode does. Nothing about cells while the board is hidden or finished.
wxString GamePanel::noteText() const {
    if (!controller_.game() || controller_.game()->status != GameStatus::Active) {
        return {};
    }
    if (const auto& hint = controller_.activeHint()) {
        return text(std::string(techniqueName(hint->technique)) + ": " + describe(*hint));
    }
    if (!hintMessage_.empty()) {
        return hintMessage_;
    }
    if (controller_.digitLock()) {
        return wxString::FromUTF8(controller_.notesMode()
                                      ? "Digit lock and notes on \xC2\xB7 pick a digit, then click cells"
                                      : "Digit lock on \xC2\xB7 pick a digit, then click cells (L)");
    }
    if (controller_.notesMode()) {
        return wxString::FromUTF8("Notes on \xC2\xB7 digits add pencil marks (N)");
    }
    return {};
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
    switch (key) {
        case WXK_UP: controller_.moveSelection(-1, 0); break;
        case WXK_DOWN: controller_.moveSelection(1, 0); break;
        case WXK_LEFT: controller_.moveSelection(0, -1); break;
        case WXK_RIGHT: controller_.moveSelection(0, 1); break;
        case WXK_BACK:
        case WXK_DELETE: controller_.eraseSelected(); break;
        case 'H':  // wx reports letters as upper case
            hint();  // reports its own change
            return true;
        case 'N': controller_.toggleNotesMode(); break;
        case 'L': controller_.toggleDigitLock(); break;
        case WXK_SPACE:
        case WXK_RETURN:
            // Only on the board itself: a focused button uses these keys to press itself.
            if (focus != board_) {
                return false;
            }
            if (controller_.game()->status == GameStatus::Paused) {
                controller_.resume();
            } else if (controller_.lockedDigit() != 0 && controller_.game()->selected) {
                controller_.activateCell(*controller_.game()->selected);
            } else {
                return false;
            }
            break;
        default:
            if (key >= '1' && key <= '9') {
                controller_.pressDigit(key - '0');
            } else if (key >= WXK_NUMPAD1 && key <= WXK_NUMPAD9) {
                controller_.pressDigit(key - WXK_NUMPAD0);
            } else {
                return false;
            }
    }
    notifyChanged();
    return true;
}

}  // namespace sudoku::ui
