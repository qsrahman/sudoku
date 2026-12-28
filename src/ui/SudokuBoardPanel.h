#pragma once

#include <wx/graphics.h>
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
    struct PaintState;

    void onPaint(wxPaintEvent& event);
    PaintState makePaintState(const GameState& game) const;
    wxGraphicsPen pen(wxGraphicsContext& gc, const wxColour& colour, double widthDip) const;
    void drawOverlay(wxGraphicsContext& gc, const Geometry& g, bool paused) const;
    void drawFrame(wxGraphicsContext& gc, const Geometry& g) const;
    void drawGridLines(wxGraphicsContext& gc, const Geometry& g, int first, int end, int step,
                       const wxColour& colour, double widthDip) const;
    void drawGrid(wxGraphicsContext& gc, const Geometry& g) const;
    void drawCellBackgrounds(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const;
    void drawCells(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const;
    void drawNotes(wxGraphicsContext& gc, const PaintState& state, CandidateMask notes, double x, double y,
                   double cell, const wxFont& noteFont, const wxFont& markFont) const;
    void drawSelection(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const;
    void onLeftDown(wxMouseEvent& event);
    void notifyChanged();

    GameController& controller_;
    Palette palette_ = lightPalette();
    DisplayOptions options_;
    wxString placeholder_;
};

}  // namespace sudoku::ui
