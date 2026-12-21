#include "app/SudokuApp.h"

#include "app/MainFrame.h"

bool SudokuApp::OnInit() {
    if (!wxApp::OnInit()) {
        return false;
    }
    auto* frame = new MainFrame();  // owned by wxWidgets; destroyed when the window closes
    frame->Show();
    return true;
}
