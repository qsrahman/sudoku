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

void SudokuBoardPanel::notifyChanged() {
    Refresh();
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

void SudokuBoardPanel::onPaint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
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
    const auto pen = [&](const wxColour& colour, double widthDip) {
        return gc.CreatePen(wxGraphicsPenInfo(colour).Width(FromDIP(1) * widthDip));
    };
    const auto cellX = [&](int col) { return g.left + col * g.cell; };
    const auto cellY = [&](int row) { return g.top + row * g.cell; };

    // Rounds the board: paints over what sticks out past the corners, then draws the outline.
    const auto frame = [&] {
        const double radius = FromDIP(BoardMetrics::cornerRadius);
        wxGraphicsPath corners = gc.CreatePath();
        corners.AddRectangle(g.left - 1, g.top - 1, g.side() + 2, g.side() + 2);
        corners.AddRoundedRectangle(g.left, g.top, g.side(), g.side(), radius);
        gc.SetBrush(gc.CreateBrush(wxBrush(GetParent()->GetBackgroundColour())));
        gc.SetPen(wxNullGraphicsPen);
        gc.FillPath(corners, wxODDEVEN_RULE);
        gc.SetPen(pen(palette_.gridThick, BoardMetrics::thickLine));
        gc.SetBrush(wxNullGraphicsBrush);
        gc.DrawRoundedRectangle(g.left, g.top, g.side(), g.side(), radius);
    };

    // Board surface.
    gc.SetPen(wxNullGraphicsPen);
    gc.SetBrush(gc.CreateBrush(wxBrush(palette_.boardBackground)));
    gc.DrawRectangle(g.left, g.top, g.side(), g.side());

    const auto& game = controller_.game();
    const bool paused = game && game->status == GameStatus::Paused;

    if (!game || paused) {
        // No grid contents: the board is hidden while paused and empty while a puzzle is being generated.
        if (!game) {
            gc.SetPen(pen(palette_.gridThin, BoardMetrics::thinLine));
            for (int i = 1; i < 9; ++i) {
                gc.StrokeLine(cellX(i), g.top, cellX(i), g.top + g.side());
                gc.StrokeLine(g.left, cellY(i), g.left + g.side(), cellY(i));
            }
        }
        const wxString title = paused ? wxString("Paused") : placeholder_;
        gc.SetFont(fontWithPixelHeight(g.cell * 0.7, wxFONTWEIGHT_BOLD), palette_.overlayText);
        drawCentered(gc, title, g.left, g.top, g.side(), g.side() - (paused ? g.cell : 0));
        if (paused) {
            gc.SetFont(fontWithPixelHeight(g.cell * 0.32, wxFONTWEIGHT_NORMAL), palette_.overlayText);
            drawCentered(gc, "Click the board or press Resume to continue", g.left, g.top + g.cell * 1.2,
                         g.side(), g.side());
        }
        frame();
        return;
    }

    const std::optional<int> selected = game->selected;
    const int focusDigit = controller_.highlightedDigit();
    auto conflicts = options_.showConflicts ? controller_.conflicts() : std::bitset<kCellCount>{};

    // Shaded cells: where the highlighted digit cannot go (the rows, columns and boxes already holding it),
    // or, with no digit to highlight, the selected cell's row, column and box.
    std::bitset<kCellCount> shaded;
    const auto shadePeers = [&](int cell) {
        for (const int peer : peersOf(cell)) {
            shaded.set(static_cast<std::size_t>(peer));
        }
    };
    if (focusDigit != 0) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (controller_.valueAt(cell) == focusDigit) {
                shadePeers(cell);
            }
        }
    } else if (selected) {
        shadePeers(*selected);
    }
    // Cells of a shown hint: the pattern cells get a solid border, cells that lose candidates a dashed one.
    std::bitset<kCellCount> hintPattern;
    std::bitset<kCellCount> hintEliminated;
    const std::optional<Deduction>& hint = controller_.activeHint();
    if (hint) {
        for (const int cell : hint->cells) {
            hintPattern.set(static_cast<std::size_t>(cell));
        }
        if (hint->placeCell >= 0) {
            hintPattern.set(static_cast<std::size_t>(hint->placeCell));
        }
        for (const Elimination& e : hint->eliminations) {
            hintEliminated.set(static_cast<std::size_t>(e.cell));
        }
    }
    // The cell a hint would fill shows only that digit, whatever is in it now.
    const int previewCell = hint ? hint->placeCell : -1;
    if (previewCell >= 0) {
        conflicts.reset(static_cast<std::size_t>(previewCell));
    }
    const auto isIncorrectShown = [&](int cell) {
        return cell != previewCell && options_.showIncorrect && controller_.isIncorrect(cell);
    };

    // Cell backgrounds, from most to least specific.
    gc.SetPen(wxNullGraphicsPen);
    for (int cell = 0; cell < kCellCount; ++cell) {
        const bool isSelected = selected && cell == *selected;
        const int value = controller_.valueAt(cell);
        wxColour fill = palette_.boardBackground;
        if (isSelected) {
            fill = palette_.selectedFill;
        } else if (conflicts.test(static_cast<std::size_t>(cell)) || isIncorrectShown(cell)) {
            fill = palette_.warningFill;
        } else if (hintPattern.test(static_cast<std::size_t>(cell)) ||
                   hintEliminated.test(static_cast<std::size_t>(cell))) {
            fill = palette_.hintFill;
        } else if (focusDigit != 0 && value == focusDigit) {
            fill = palette_.matchFill;
        } else if (shaded.test(static_cast<std::size_t>(cell))) {
            fill = palette_.peerFill;
        }
        if (fill != palette_.boardBackground) {
            gc.SetBrush(gc.CreateBrush(wxBrush(fill)));
            gc.DrawRectangle(cellX(colOf(cell)), cellY(rowOf(cell)), g.cell, g.cell);
        }
    }

    // Grid: thin lines everywhere, then heavier lines on the 3x3 box boundaries.
    gc.SetPen(pen(palette_.gridThin, BoardMetrics::thinLine));
    for (int i = 1; i < 9; ++i) {
        gc.StrokeLine(cellX(i), g.top, cellX(i), g.top + g.side());
        gc.StrokeLine(g.left, cellY(i), g.left + g.side(), cellY(i));
    }
    gc.SetPen(pen(palette_.gridThick, BoardMetrics::thickLine));
    for (int i = 3; i < 9; i += 3) {
        gc.StrokeLine(cellX(i), g.top, cellX(i), g.top + g.side());
        gc.StrokeLine(g.left, cellY(i), g.left + g.side(), cellY(i));
    }

    // Values and notes. Clues are bold and dark; the player's entries are regular weight in the accent
    // colour, so the two differ by more than colour. Warnings add a shape: a border for a rule conflict and
    // a cross mark for an incorrect entry.
    const wxFont clueFont = fontWithPixelHeight(g.cell * BoardMetrics::valueFontRatio, wxFONTWEIGHT_BOLD);
    const wxFont entryFont = fontWithPixelHeight(g.cell * BoardMetrics::valueFontRatio, wxFONTWEIGHT_NORMAL);
    const wxFont noteFont = fontWithPixelHeight(g.cell * BoardMetrics::noteFontRatio, wxFONTWEIGHT_NORMAL);
    const wxFont markFont = fontWithPixelHeight(g.cell * BoardMetrics::markFontRatio, wxFONTWEIGHT_BOLD);
    for (int cell = 0; cell < kCellCount; ++cell) {
        const double x = cellX(colOf(cell));
        const double y = cellY(rowOf(cell));
        const int value = controller_.valueAt(cell);
        const bool preview = cell == previewCell;
        const bool conflict = conflicts.test(static_cast<std::size_t>(cell));
        const bool incorrect = isIncorrectShown(cell);

        if (value != 0 && !preview) {
            const bool clue = controller_.isClue(cell);
            const wxColour colour = (conflict || incorrect) ? palette_.warning
                                    : clue                  ? palette_.clueText
                                                            : palette_.playerText;
            gc.SetFont(clue ? clueFont : entryFont, colour);
            drawCentered(gc, wxString::Format("%d", value), x, y, g.cell, g.cell);
        } else if (!preview && game->notes[static_cast<std::size_t>(cell)] != 0) {
            const double sub = g.cell / 3;
            for (int digit = 1; digit <= 9; ++digit) {
                if ((game->notes[static_cast<std::size_t>(cell)] & digitMask(digit)) != 0) {
                    const double noteX = x + ((digit - 1) % 3) * sub;
                    const double noteY = y + ((digit - 1) / 3) * sub;
                    const bool match = digit == focusDigit;
                    if (match) {  // a filled tile and bold type, so it stands out by more than colour
                        gc.SetPen(wxNullGraphicsPen);
                        gc.SetBrush(gc.CreateBrush(wxBrush(palette_.selectionBorder)));
                        gc.DrawRoundedRectangle(noteX + 1, noteY + 1, sub - 2, sub - 2, FromDIP(3));
                    }
                    gc.SetFont(match ? markFont : noteFont,
                               match ? palette_.boardBackground : palette_.notesText);
                    drawCentered(gc, wxString::Format("%d", digit), noteX, noteY, sub, sub);
                }
            }
        }
        if (hintPattern.test(static_cast<std::size_t>(cell)) || hintEliminated.test(static_cast<std::size_t>(cell))) {
            const double inset = FromDIP(3);
            const bool dashed = !hintPattern.test(static_cast<std::size_t>(cell));
            gc.SetPen(gc.CreatePen(wxGraphicsPenInfo(palette_.hintBorder)
                                       .Width(FromDIP(1) * BoardMetrics::conflictBorder)
                                       .Style(dashed ? wxPENSTYLE_SHORT_DASH : wxPENSTYLE_SOLID)));
            gc.SetBrush(wxNullGraphicsBrush);
            gc.DrawRectangle(x + inset, y + inset, g.cell - 2 * inset, g.cell - 2 * inset);
        }
        if (preview) {  // the digit the hint would enter
            gc.SetFont(entryFont, palette_.hintBorder);
            drawCentered(gc, wxString::Format("%d", hint->placeDigit), x, y, g.cell, g.cell);
        }
        if (conflict) {
            const double inset = FromDIP(2);
            gc.SetPen(pen(palette_.warning, BoardMetrics::conflictBorder));
            gc.SetBrush(wxNullGraphicsBrush);
            gc.DrawRectangle(x + inset, y + inset, g.cell - 2 * inset, g.cell - 2 * inset);
        }
        if (incorrect) {
            gc.SetFont(markFont, palette_.warning);
            drawCentered(gc, wxString::FromUTF8("\xC3\x97"), x + g.cell * 0.68, y + g.cell * 0.02,
                         g.cell * 0.3, g.cell * 0.3);
        }
    }

    frame();

    // The selected cell stays obvious on top of every highlight.
    if (selected) {
        const double inset = FromDIP(1);
        gc.SetPen(pen(palette_.selectionBorder, BoardMetrics::selectionBorder));
        gc.SetBrush(wxNullGraphicsBrush);
        gc.DrawRectangle(cellX(colOf(*selected)) + inset, cellY(rowOf(*selected)) + inset,
                         g.cell - 2 * inset, g.cell - 2 * inset);
    }
}

}  // namespace sudoku::ui
