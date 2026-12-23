#include <wx/app.h>

#include "app/MainFrame.h"

class SudokuApp : public wxApp {
public:
    bool OnInit() override {
        if (!wxApp::OnInit()) {
            return false;
        }
        SetAppName("Sudoku");  // names the per-user data directory, the window and the About box
        auto* frame = new MainFrame();  // owned by wxWidgets; destroyed when the window closes
        frame->Show();
        return true;
    }
};

wxIMPLEMENT_APP(SudokuApp);
