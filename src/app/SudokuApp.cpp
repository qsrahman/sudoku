#include "app/SudokuApp.h"

#include "app/MainFrame.h"

bool SudokuApp::OnInit() {
    if (!wxApp::OnInit()) {
        return false;
    }
    SetAppName("Sudoku");  // names the per-user data directory
    auto* frame = new MainFrame();  // owned by wxWidgets; destroyed when the window closes
    frame->Show();
    return true;
}
