#include "app/MainFrame.h"

#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include "sudoku/AppInfo.h"

MainFrame::MainFrame()
    : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(sudoku::appName().data(), sudoku::appName().size()),
              wxDefaultPosition, wxDefaultSize) {
    SetClientSize(FromDIP(wxSize(960, 640)));
    SetMinClientSize(FromDIP(wxSize(420, 640)));

    auto* panel = new wxPanel(this);
    auto* label = new wxStaticText(panel, wxID_ANY, "Sudoku");
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->AddStretchSpacer();
    sizer->Add(label, wxSizerFlags().CenterHorizontal());
    sizer->AddStretchSpacer();
    panel->SetSizer(sizer);

    Centre();
}
