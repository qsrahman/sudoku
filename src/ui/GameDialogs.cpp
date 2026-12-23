#include "ui/GameDialogs.h"

#include <string>

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include "game/TimeFormat.h"

namespace sudoku::ui {

namespace {

constexpr int kFirstChoice = wxID_HIGHEST + 1;
constexpr int kSecondChoice = wxID_HIGHEST + 2;

// A dialog with a heading, the game's summary, and two buttons. Returns the id of the button pressed, or
// wxID_CANCEL if the dialog was dismissed with Escape and `escapeId` is wxID_CANCEL.
int runSummaryDialog(wxWindow* parent, const wxString& title, const wxString& heading, const wxString& message,
                     const GameState& state, std::chrono::steady_clock::duration elapsed,
                     const wxString& firstLabel, const wxString& secondLabel, int escapeId) {
    wxDialog dialog(parent, wxID_ANY, title);
    auto* root = new wxBoxSizer(wxVERTICAL);

    auto* headingLabel = new wxStaticText(&dialog, wxID_ANY, heading);
    wxFont headingFont = headingLabel->GetFont();
    headingFont.SetWeight(wxFONTWEIGHT_BOLD);
    headingFont.SetPointSize(headingFont.GetPointSize() * 3 / 2);
    headingLabel->SetFont(headingFont);
    root->Add(headingLabel, wxSizerFlags().Border(wxALL, dialog.FromDIP(14)));

    root->Add(new wxStaticText(&dialog, wxID_ANY, message),
              wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, dialog.FromDIP(14)));

    auto* facts = new wxFlexGridSizer(2, dialog.FromDIP(6), dialog.FromDIP(20));
    const auto addFact = [&](const wxString& name, const wxString& value) {
        facts->Add(new wxStaticText(&dialog, wxID_ANY, name));
        facts->Add(new wxStaticText(&dialog, wxID_ANY, value));
    };
    addFact("Difficulty", wxString::FromUTF8(std::string(difficultyName(state.difficulty))));
    addFact("Time", wxString::FromUTF8(formatElapsed(elapsed)));
    addFact("Mistakes", wxString::Format("%d", state.mistakes));
    addFact("Hints used", wxString::Format("%d", state.hints));
    root->Add(facts, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, dialog.FromDIP(14)));

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* first = new wxButton(&dialog, kFirstChoice, firstLabel);
    auto* second = new wxButton(&dialog, kSecondChoice, secondLabel);
    first->SetDefault();
    buttons->Add(first, wxSizerFlags().Border(wxRIGHT, dialog.FromDIP(8)));
    buttons->Add(second);
    root->Add(buttons, wxSizerFlags().Right().Border(wxALL, dialog.FromDIP(14)));

    first->Bind(wxEVT_BUTTON, [&dialog](wxCommandEvent&) { dialog.EndModal(kFirstChoice); });
    second->Bind(wxEVT_BUTTON, [&dialog](wxCommandEvent&) { dialog.EndModal(kSecondChoice); });
    if (escapeId == wxID_CANCEL) {
        // SetEscapeId works by pressing the button with that id, and there is no Cancel button here.
        dialog.Bind(wxEVT_CHAR_HOOK, [&dialog](wxKeyEvent& event) {
            if (event.GetKeyCode() == WXK_ESCAPE) {
                dialog.EndModal(wxID_CANCEL);
            } else {
                event.Skip();
            }
        });
    } else {
        dialog.SetEscapeId(escapeId);
    }
    dialog.SetSizerAndFit(root);
    dialog.CentreOnParent();
    return dialog.ShowModal();
}

}  // namespace

CompletionChoice showCompletionDialog(wxWindow* parent, const GameState& state,
                                      std::chrono::steady_clock::duration elapsed,
                                      std::optional<std::chrono::milliseconds> previousBest) {
    const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed);
    const wxString best = (!previousBest || time < *previousBest)
                              ? wxString("New personal best!")
                              : "Personal best: " + wxString::FromUTF8(formatElapsed(*previousBest));
    const int result = runSummaryDialog(parent, "Puzzle complete", "Puzzle complete", best, state, elapsed,
                                        "New Game", "Review Board", kSecondChoice);
    return result == kFirstChoice ? CompletionChoice::NewGame : CompletionChoice::ReviewBoard;
}

FailureChoice showFailedDialog(wxWindow* parent, const GameState& state,
                               std::chrono::steady_clock::duration elapsed) {
    const int result = runSummaryDialog(parent, "Too many mistakes", "Too many mistakes",
                                        "You reached the mistake limit. Your board is kept as it is.", state,
                                        elapsed, "Retry", "New Game", wxID_CANCEL);
    switch (result) {
        case kFirstChoice: return FailureChoice::Retry;
        case kSecondChoice: return FailureChoice::NewGame;
        default: return FailureChoice::Dismissed;
    }
}

}  // namespace sudoku::ui
