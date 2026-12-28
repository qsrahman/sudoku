// The controls of GamePanel: building them, and the helpers they share.
#include "ui/GamePanel.h"

#include <functional>
#include <utility>

#include <wx/bmpbuttn.h>
#include <wx/button.h>
#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>

#include "ui/DifficultyLabels.h"
#include "ui/GameEvents.h"
#include "ui/GamePanelMetrics.h"

namespace sudoku::ui {

namespace {

wxFont scaledFont(const wxFont& base, double factor, wxFontWeight weight) {
    wxFont font = base;
    font.SetFractionalPointSize(base.GetFractionalPointSize() * factor);
    font.SetWeight(weight);
    return font;
}

}  // namespace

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

}  // namespace sudoku::ui
