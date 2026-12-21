#pragma once

#include <wx/panel.h>

#include "game/GameController.h"
#include "ui/Theme.h"

namespace sudoku::ui {

// Which assistance is shown on the board. These are display choices only; the controller always counts
// mistakes.
struct DisplayOptions {
    bool showConflicts = true;
    bool showIncorrect = false;
};

// The 9x9 board: one custom-drawn panel (not 81 controls). It draws the controller's state and turns
// pointer clicks into cell selections; it contains no Sudoku rules. Keyboard shortcuts are handled by
// GamePanel so that they work whichever gameplay control has focus.
class SudokuBoardPanel : public wxPanel {
public:
    SudokuBoardPanel(wxWindow* parent, GameController& controller);

    void setPalette(const Palette& palette) {
        palette_ = palette;
        Refresh();
    }
    void setDisplayOptions(const DisplayOptions& options);
    // Shown on the empty board while no game exists (for example "Generating…").
    void setPlaceholder(const wxString& text);

    bool AcceptsFocus() const override { return true; }

private:
    struct Geometry {
        double left = 0;
        double top = 0;
        double cell = 0;
        double side() const { return cell * 9; }
    };

    Geometry geometry() const;
    int cellAt(const wxPoint& point) const;
    void onPaint(wxPaintEvent& event);
    void onLeftDown(wxMouseEvent& event);
    void notifyChanged();

    GameController& controller_;
    Palette palette_ = lightPalette();
    DisplayOptions options_;
    wxString placeholder_;
};

}  // namespace sudoku::ui
