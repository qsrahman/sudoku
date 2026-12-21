#include "ui/StatisticsDialog.h"

#include <string>

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include "game/TimeFormat.h"

namespace sudoku::ui {

namespace {

constexpr int kResetId = wxID_HIGHEST + 1;

wxString timeText(const std::optional<std::chrono::milliseconds>& time) {
    return time ? wxString::FromUTF8(formatElapsed(*time)) : wxString::FromUTF8("\xE2\x80\x94");  // em dash
}

wxString durationText(std::chrono::milliseconds time) {
    return wxString::FromUTF8(formatElapsed(time));
}

}  // namespace

bool showStatisticsDialog(wxWindow* parent, const Statistics& stats) {
    wxDialog dialog(parent, wxID_ANY, "Statistics");
    const int pad = dialog.FromDIP(14);
    auto* root = new wxBoxSizer(wxVERTICAL);

    const auto bold = [&](wxStaticText* label) {
        wxFont font = label->GetFont();
        font.SetWeight(wxFONTWEIGHT_BOLD);
        label->SetFont(font);
        return label;
    };

    auto* table = new wxFlexGridSizer(5, dialog.FromDIP(6), dialog.FromDIP(20));
    for (const char* heading : { "Difficulty", "Played", "Completed", "Best time", "Average time" }) {
        table->Add(bold(new wxStaticText(&dialog, wxID_ANY, heading)));
    }
    for (int d = 0; d < kDifficultyCount; ++d) {
        const DifficultyStats& level = stats.byDifficulty[static_cast<std::size_t>(d)];
        table->Add(new wxStaticText(&dialog, wxID_ANY,
                                    wxString::FromUTF8(std::string(difficultyName(static_cast<Difficulty>(d))))));
        table->Add(new wxStaticText(&dialog, wxID_ANY, wxString::Format("%d", level.played)));
        table->Add(new wxStaticText(&dialog, wxID_ANY, wxString::Format("%d", level.completed)));
        table->Add(new wxStaticText(&dialog, wxID_ANY, timeText(level.bestTime)));
        table->Add(new wxStaticText(&dialog, wxID_ANY, timeText(level.averageTime)));
    }
    root->Add(table, wxSizerFlags().Border(wxALL, pad));

    auto* totals = new wxFlexGridSizer(2, dialog.FromDIP(6), dialog.FromDIP(20));
    const auto addTotal = [&](const wxString& name, const wxString& value) {
        totals->Add(new wxStaticText(&dialog, wxID_ANY, name));
        totals->Add(new wxStaticText(&dialog, wxID_ANY, value));
    };
    addTotal("Games started", wxString::Format("%d", stats.started));
    addTotal("Games completed", wxString::Format("%d", stats.completed));
    addTotal("Games failed", wxString::Format("%d", stats.failed));
    addTotal("Games abandoned", wxString::Format("%d", stats.abandoned));
    addTotal("Time in completed games", durationText(stats.completedPlayTime));
    addTotal("Total mistakes", wxString::Format("%d", stats.totalMistakes));
    addTotal("Total hints used", wxString::Format("%d", stats.totalHints));
    addTotal("Current winning streak", wxString::Format("%d", stats.currentStreak));
    addTotal("Longest winning streak", wxString::Format("%d", stats.longestStreak));
    root->Add(totals, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, pad));

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* reset = new wxButton(&dialog, kResetId, "Reset Statistics…");
    auto* close = new wxButton(&dialog, wxID_CLOSE, "Close");
    close->SetDefault();
    buttons->Add(reset);
    buttons->AddStretchSpacer();
    buttons->Add(close);
    root->Add(buttons, wxSizerFlags().Expand().Border(wxALL, pad));

    bool resetConfirmed = false;
    reset->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) {
        wxMessageDialog confirm(&dialog, "Reset all statistics?", "Reset statistics",
                                wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
        confirm.SetExtendedMessage(
            "This permanently deletes the record of every finished game, which is what the statistics are "
            "calculated from. It cannot be undone.");
        confirm.SetYesNoLabels("Delete Records", "Cancel");
        if (confirm.ShowModal() == wxID_YES) {
            resetConfirmed = true;
            dialog.EndModal(kResetId);
        }
    });
    close->Bind(wxEVT_BUTTON, [&dialog](wxCommandEvent&) { dialog.EndModal(wxID_CLOSE); });
    dialog.SetEscapeId(wxID_CLOSE);
    dialog.SetSizerAndFit(root);
    dialog.CentreOnParent();
    dialog.ShowModal();
    return resetConfirmed;
}

}  // namespace sudoku::ui
