#include "ui/SettingsDialog.h"

#include <string>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

namespace sudoku::ui {

bool showSettingsDialog(wxWindow* parent, Settings& settings) {
    wxDialog dialog(parent, wxID_ANY, "Settings");
    const int pad = dialog.FromDIP(12);
    auto* root = new wxBoxSizer(wxVERTICAL);

    auto* grid = new wxFlexGridSizer(2, dialog.FromDIP(8), dialog.FromDIP(12));
    grid->Add(new wxStaticText(&dialog, wxID_ANY, "Theme"), wxSizerFlags().CenterVertical());
    auto* theme = new wxChoice(&dialog, wxID_ANY);
    theme->Append("System");
    theme->Append("Light");
    theme->Append("Dark");
    theme->SetSelection(static_cast<int>(settings.theme));
    theme->SetToolTip("System follows the operating system. Light and Dark override it for the whole application");
    grid->Add(theme);

    grid->Add(new wxStaticText(&dialog, wxID_ANY, "Default difficulty"), wxSizerFlags().CenterVertical());
    auto* difficulty = new wxChoice(&dialog, wxID_ANY);
    for (int d = 0; d < kDifficultyCount; ++d) {
        difficulty->Append(wxString::FromUTF8(std::string(difficultyName(static_cast<Difficulty>(d)))));
    }
    difficulty->SetSelection(static_cast<int>(settings.defaultDifficulty));
    grid->Add(difficulty);

    grid->Add(new wxStaticText(&dialog, wxID_ANY, "Mistake limit (0 = unlimited)"),
              wxSizerFlags().CenterVertical());
    auto* limit = new wxSpinCtrl(&dialog, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0,
                                 kMaxMistakeLimit, settings.mistakeLimit);
    grid->Add(limit);
    root->Add(grid, wxSizerFlags().Border(wxALL, pad));

    const auto addCheck = [&](const wxString& label, bool value, const wxString& tip) {
        auto* box = new wxCheckBox(&dialog, wxID_ANY, label);
        box->SetValue(value);
        box->SetToolTip(tip);
        root->Add(box, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, pad));
        return box;
    };
    auto* conflicts = addCheck("Highlight conflicting digits", settings.highlightConflicts,
                               "Mark digits that repeat in a row, column or box");
    auto* incorrect = addCheck("Mark incorrect entries", settings.checkIncorrect,
                               "Mark entries that differ from the solution. Mistakes are counted either way");
    auto* peerNotes = addCheck("Remove entered digit from notes of related cells", settings.removePeerNotes,
                               "When you enter a digit, clear it from pencil marks in its row, column and box");
    auto* timer = addCheck("Show timer", settings.showTimer, "The clock keeps running when hidden");
    auto* confirm = addCheck("Confirm before abandoning or restarting a game", settings.confirmAbandon,
                             "Ask before a new game or restart discards your progress");

    root->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL),
              wxSizerFlags().Expand().Border(wxALL, pad));
    dialog.SetSizerAndFit(root);
    dialog.CentreOnParent();

    if (dialog.ShowModal() != wxID_OK) {
        return false;
    }
    settings.theme = static_cast<Theme>(theme->GetSelection());
    settings.defaultDifficulty = static_cast<Difficulty>(difficulty->GetSelection());
    settings.mistakeLimit = limit->GetValue();
    settings.highlightConflicts = conflicts->GetValue();
    settings.checkIncorrect = incorrect->GetValue();
    settings.removePeerNotes = peerNotes->GetValue();
    settings.showTimer = timer->GetValue();
    settings.confirmAbandon = confirm->GetValue();
    return true;
}

}  // namespace sudoku::ui
