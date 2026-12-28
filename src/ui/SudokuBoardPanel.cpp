#include "ui/SudokuBoardPanel.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <memory>
#include <optional>

#include <wx/dcbuffer.h>
#include <wx/graphics.h>

#include "ui/GameEvents.h"

namespace sudoku::ui {

namespace {

wxFont fontWithPixelHeight(double pixels, wxFontWeight weight) {
    wxFont font(*wxNORMAL_FONT);
    font.SetPixelSize(wxSize(0, std::max(1, static_cast<int>(pixels))));
    font.SetWeight(weight);
    return font;
}

void drawCentered(wxGraphicsContext& gc, const wxString& text, double x, double y, double w, double h) {
    wxDouble textW = 0;
    wxDouble textH = 0;
    wxDouble descent = 0;
    wxDouble leading = 0;
    gc.GetTextExtent(text, &textW, &textH, &descent, &leading);
    gc.DrawText(text, x + (w - textW) / 2, y + (h - textH) / 2);
}

}  // namespace

SudokuBoardPanel::SudokuBoardPanel(wxWindow* parent, GameController& controller)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize), controller_(controller) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);  // we paint everything, through a buffered DC
    SetName("Sudoku board");
    SetMinSize(FromDIP(wxSize(270, 270)));
    SetInitialSize(FromDIP(wxSize(480, 480)));
    Bind(wxEVT_PAINT, &SudokuBoardPanel::onPaint, this);
    Bind(wxEVT_LEFT_DOWN, &SudokuBoardPanel::onLeftDown, this);
    Bind(wxEVT_RIGHT_DOWN, [this](wxMouseEvent& event) {
        SetFocus();
        const int cell = cellAt(event.GetPosition());
        if (cell >= 0 && controller_.noteCell(cell)) {
            notifyChanged();
        }
    });
    Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
        Refresh();
        event.Skip();
    });
}

void SudokuBoardPanel::setDisplayOptions(const DisplayOptions& options) {
    options_ = options;
    Refresh();
}

void SudokuBoardPanel::setPlaceholder(const wxString& text) {
    placeholder_ = text;
    Refresh();
}

SudokuBoardPanel::Geometry SudokuBoardPanel::geometry() const {
    const wxSize size = GetClientSize();
    const double margin = FromDIP(BoardMetrics::margin);
    const double side = std::max(0.0, std::min(size.x, size.y) - 2 * margin);
    Geometry g;
    // Whole pixels only: fractional cells put grid lines on different sub-pixel offsets, which shimmers
    // and makes the lines uneven while the board is being resized.
    g.cell = std::floor(side / 9);
    g.left = std::floor((size.x - g.side()) / 2);
    g.top = std::floor((size.y - g.side()) / 2);
    return g;
}

int SudokuBoardPanel::cellAt(const wxPoint& point) const {
    const Geometry g = geometry();
    if (g.cell <= 0) {
        return -1;
    }
    const double x = point.x - g.left;
    const double y = point.y - g.top;
    if (x < 0 || y < 0 || x >= g.side() || y >= g.side()) {
        return -1;
    }
    return cellIndex(static_cast<int>(y / g.cell), static_cast<int>(x / g.cell));
}

// The frame answers by refreshing every view, this board included.
void SudokuBoardPanel::notifyChanged() {
    wxCommandEvent event(EVT_GAME_CHANGED, GetId());
    event.SetEventObject(this);
    ProcessWindowEvent(event);
}

void SudokuBoardPanel::onLeftDown(wxMouseEvent& event) {
    SetFocus();
    const auto& game = controller_.game();
    if (!game) {
        return;
    }
    if (game->status == GameStatus::Paused) {
        controller_.resume();  // the paused board is hidden; a click brings it back
        notifyChanged();
        return;
    }
    const int cell = cellAt(event.GetPosition());
    if (cell >= 0 && controller_.activateCell(cell)) {
        notifyChanged();
    }
}

// What one paint needs to know about the game, worked out once so the drawing steps only read it.
struct SudokuBoardPanel::PaintState {
    const GameState& game;
    std::optional<int> selected;
    int focusDigit = 0;
    std::bitset<kCellCount> conflicts;
    // Cells where the highlighted digit cannot go (the rows, columns and boxes already holding it), or, with no
    // digit to highlight, the selected cell's row, column and box.
    std::bitset<kCellCount> shaded;
    // Cells of a shown hint: the pattern cells get a solid border, cells that lose candidates a dashed one.
    std::bitset<kCellCount> hintPattern;
    std::bitset<kCellCount> hintEliminated;
    const Deduction* hint = nullptr;
    // The cell a hint would fill shows only that digit, whatever is in it now.
    int previewCell = -1;
    bool showIncorrect = false;

    bool incorrectShown(const GameController& controller, int cell) const {
        return cell != previewCell && showIncorrect && controller.isIncorrect(cell);
    }
};

SudokuBoardPanel::PaintState SudokuBoardPanel::makePaintState(const GameState& game) const {
    PaintState state{ game, game.selected, controller_.highlightedDigit(), {}, {}, {}, {}, nullptr, -1,
                      options_.showIncorrect };
    if (options_.showConflicts) {
        state.conflicts = controller_.conflicts();
    }

    const auto shadePeers = [&](int cell) {
        for (const int peer : peersOf(cell)) {
            state.shaded.set(sz(peer));
        }
    };
    if (state.focusDigit != 0) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (controller_.valueAt(cell) == state.focusDigit) {
                shadePeers(cell);
            }
        }
    } else if (state.selected) {
        shadePeers(*state.selected);
    }

    if (const std::optional<Deduction>& hint = controller_.activeHint()) {
        state.hint = &*hint;
        for (const int cell : hint->cells) {
            state.hintPattern.set(sz(cell));
        }
        if (hint->placeCell >= 0) {
            state.hintPattern.set(sz(hint->placeCell));
            state.previewCell = hint->placeCell;
            state.conflicts.reset(sz(hint->placeCell));
        }
        for (const Elimination& e : hint->eliminations) {
            state.hintEliminated.set(sz(e.cell));
        }
    }
    return state;
}

wxGraphicsPen SudokuBoardPanel::pen(wxGraphicsContext& gc, const wxColour& colour, double widthDip) const {
    return gc.CreatePen(wxGraphicsPenInfo(colour).Width(FromDIP(1) * widthDip));
}

void SudokuBoardPanel::onPaint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(palette_.windowBackground));
    dc.Clear();

    std::unique_ptr<wxGraphicsContext> gcPtr(wxGraphicsContext::Create(dc));
    if (!gcPtr) {
        return;
    }
    wxGraphicsContext& gc = *gcPtr;
    gc.SetAntialiasMode(wxANTIALIAS_DEFAULT);

    const Geometry g = geometry();
    if (g.cell <= 0) {
        return;
    }

    gc.SetPen(wxNullGraphicsPen);
    gc.SetBrush(gc.CreateBrush(wxBrush(palette_.boardBackground)));
    gc.DrawRectangle(g.left, g.top, g.side(), g.side());

    const auto& game = controller_.game();
    if (!game || game->status == GameStatus::Paused) {
        // No grid contents: the board is hidden while paused and empty while a puzzle is being generated.
        drawOverlay(gc, g, game.has_value());
        drawFrame(gc, g);
        return;
    }

    const PaintState state = makePaintState(*game);
    drawCellBackgrounds(gc, g, state);
    drawGrid(gc, g);
    drawCells(gc, g, state);
    drawFrame(gc, g);
    drawSelection(gc, g, state);
}

void SudokuBoardPanel::drawOverlay(wxGraphicsContext& gc, const Geometry& g, bool paused) const {
    if (!paused) {
        drawGridLines(gc, g, 1, 9, 1, palette_.gridThin, BoardMetrics::thinLine);
    }
    const wxString title = paused ? wxString("Paused") : placeholder_;
    gc.SetFont(fontWithPixelHeight(g.cell * 0.7, wxFONTWEIGHT_BOLD), palette_.overlayText);
    drawCentered(gc, title, g.left, g.top, g.side(), g.side() - (paused ? g.cell : 0));
    if (paused) {
        gc.SetFont(fontWithPixelHeight(g.cell * 0.32, wxFONTWEIGHT_NORMAL), palette_.overlayText);
        drawCentered(gc, "Click the board or press Resume to continue", g.left, g.top + g.cell * 1.2, g.side(),
                     g.side());
    }
}

// Rounds the board: paints over what sticks out past the corners, then draws the outline.
void SudokuBoardPanel::drawFrame(wxGraphicsContext& gc, const Geometry& g) const {
    const double radius = FromDIP(BoardMetrics::cornerRadius);
    wxGraphicsPath corners = gc.CreatePath();
    corners.AddRectangle(g.left - 1, g.top - 1, g.side() + 2, g.side() + 2);
    corners.AddRoundedRectangle(g.left, g.top, g.side(), g.side(), radius);
    gc.SetBrush(gc.CreateBrush(wxBrush(palette_.windowBackground)));
    gc.SetPen(wxNullGraphicsPen);
    gc.FillPath(corners, wxODDEVEN_RULE);
    gc.SetPen(pen(gc, palette_.gridThick, BoardMetrics::thickLine));
    gc.SetBrush(wxNullGraphicsBrush);
    gc.DrawRoundedRectangle(g.left, g.top, g.side(), g.side(), radius);
}

// Lines at the cell boundaries first, first + step, ... below `end`, across the whole board.
void SudokuBoardPanel::drawGridLines(wxGraphicsContext& gc, const Geometry& g, int first, int end, int step,
                                     const wxColour& colour, double widthDip) const {
    gc.SetPen(pen(gc, colour, widthDip));
    for (int i = first; i < end; i += step) {
        gc.StrokeLine(g.left + i * g.cell, g.top, g.left + i * g.cell, g.top + g.side());
        gc.StrokeLine(g.left, g.top + i * g.cell, g.left + g.side(), g.top + i * g.cell);
    }
}

// Thin lines everywhere, then heavier lines on the 3x3 box boundaries.
void SudokuBoardPanel::drawGrid(wxGraphicsContext& gc, const Geometry& g) const {
    drawGridLines(gc, g, 1, 9, 1, palette_.gridThin, BoardMetrics::thinLine);
    drawGridLines(gc, g, 3, 9, 3, palette_.gridThick, BoardMetrics::thickLine);
}

// From most to least specific.
void SudokuBoardPanel::drawCellBackgrounds(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const {
    gc.SetPen(wxNullGraphicsPen);
    for (int cell = 0; cell < kCellCount; ++cell) {
        const std::size_t i = sz(cell);
        wxColour fill = palette_.boardBackground;
        if (state.selected && cell == *state.selected) {
            fill = palette_.selectedFill;
        } else if (state.conflicts.test(i) || state.incorrectShown(controller_, cell)) {
            fill = palette_.warningFill;
        } else if (state.hintPattern.test(i) || state.hintEliminated.test(i)) {
            fill = palette_.hintFill;
        } else if (state.focusDigit != 0 && controller_.valueAt(cell) == state.focusDigit) {
            fill = palette_.matchFill;
        } else if (state.shaded.test(i)) {
            fill = palette_.peerFill;
        }
        if (fill != palette_.boardBackground) {
            gc.SetBrush(gc.CreateBrush(wxBrush(fill)));
            gc.DrawRectangle(g.left + colOf(cell) * g.cell, g.top + rowOf(cell) * g.cell, g.cell, g.cell);
        }
    }
}

// Values and notes. Clues are bold and dark; the player's entries are regular weight in the accent colour, so
// the two differ by more than colour. Warnings add a shape: a border for a rule conflict and a cross mark for
// an incorrect entry.
void SudokuBoardPanel::drawCells(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const {
    const wxFont clueFont = fontWithPixelHeight(g.cell * BoardMetrics::valueFontRatio, wxFONTWEIGHT_BOLD);
    const wxFont entryFont = fontWithPixelHeight(g.cell * BoardMetrics::valueFontRatio, wxFONTWEIGHT_NORMAL);
    const wxFont noteFont = fontWithPixelHeight(g.cell * BoardMetrics::noteFontRatio, wxFONTWEIGHT_NORMAL);
    const wxFont markFont = fontWithPixelHeight(g.cell * BoardMetrics::markFontRatio, wxFONTWEIGHT_BOLD);
    for (int cell = 0; cell < kCellCount; ++cell) {
        const std::size_t i = sz(cell);
        const double x = g.left + colOf(cell) * g.cell;
        const double y = g.top + rowOf(cell) * g.cell;
        const int value = controller_.valueAt(cell);
        const bool preview = cell == state.previewCell;
        const bool conflict = state.conflicts.test(i);
        const bool incorrect = state.incorrectShown(controller_, cell);

        if (value != 0 && !preview) {
            const bool clue = controller_.isClue(cell);
            const wxColour colour = (conflict || incorrect) ? palette_.warning
                                    : clue                  ? palette_.clueText
                                                            : palette_.playerText;
            gc.SetFont(clue ? clueFont : entryFont, colour);
            drawCentered(gc, wxString::Format("%d", value), x, y, g.cell, g.cell);
        } else if (!preview && state.game.notes[i] != 0) {
            drawNotes(gc, state, state.game.notes[i], x, y, g.cell, noteFont, markFont);
        }
        if (state.hintPattern.test(i) || state.hintEliminated.test(i)) {
            const double inset = FromDIP(3);
            const bool dashed = !state.hintPattern.test(i);
            gc.SetPen(gc.CreatePen(wxGraphicsPenInfo(palette_.hintBorder)
                                       .Width(FromDIP(1) * BoardMetrics::conflictBorder)
                                       .Style(dashed ? wxPENSTYLE_SHORT_DASH : wxPENSTYLE_SOLID)));
            gc.SetBrush(wxNullGraphicsBrush);
            gc.DrawRectangle(x + inset, y + inset, g.cell - 2 * inset, g.cell - 2 * inset);
        }
        if (preview) {  // the digit the hint would enter
            gc.SetFont(entryFont, palette_.hintBorder);
            drawCentered(gc, wxString::Format("%d", state.hint->placeDigit), x, y, g.cell, g.cell);
        }
        if (conflict) {
            const double inset = FromDIP(2);
            gc.SetPen(pen(gc, palette_.warning, BoardMetrics::conflictBorder));
            gc.SetBrush(wxNullGraphicsBrush);
            gc.DrawRectangle(x + inset, y + inset, g.cell - 2 * inset, g.cell - 2 * inset);
        }
        if (incorrect) {
            gc.SetFont(markFont, palette_.warning);
            drawCentered(gc, wxString::FromUTF8("\xC3\x97"), x + g.cell * 0.68, y + g.cell * 0.02, g.cell * 0.3,
                         g.cell * 0.3);
        }
    }
}

// Pencil marks on a 3x3 grid inside the cell at (x, y).
void SudokuBoardPanel::drawNotes(wxGraphicsContext& gc, const PaintState& state, CandidateMask notes, double x,
                                 double y, double cell, const wxFont& noteFont, const wxFont& markFont) const {
    const double sub = cell / 3;
    for (int digit = 1; digit <= 9; ++digit) {
        if ((notes & digitMask(digit)) == 0) {
            continue;
        }
        const double noteX = x + ((digit - 1) % 3) * sub;
        const double noteY = y + ((digit - 1) / 3) * sub;
        const bool match = digit == state.focusDigit;
        if (match) {  // a filled tile and bold type, so it stands out by more than colour
            gc.SetPen(wxNullGraphicsPen);
            gc.SetBrush(gc.CreateBrush(wxBrush(palette_.selectionBorder)));
            gc.DrawRoundedRectangle(noteX + 1, noteY + 1, sub - 2, sub - 2, FromDIP(3));
        }
        gc.SetFont(match ? markFont : noteFont, match ? palette_.boardBackground : palette_.notesText);
        drawCentered(gc, wxString::Format("%d", digit), noteX, noteY, sub, sub);
    }
}

// The selected cell stays obvious on top of every highlight.
void SudokuBoardPanel::drawSelection(wxGraphicsContext& gc, const Geometry& g, const PaintState& state) const {
    if (!state.selected) {
        return;
    }
    const double inset = FromDIP(1);
    gc.SetPen(pen(gc, palette_.selectionBorder, BoardMetrics::selectionBorder));
    gc.SetBrush(wxNullGraphicsBrush);
    gc.DrawRectangle(g.left + colOf(*state.selected) * g.cell + inset, g.top + rowOf(*state.selected) * g.cell + inset,
                     g.cell - 2 * inset, g.cell - 2 * inset);
}

}  // namespace sudoku::ui
