#pragma once

#include <string>

#include <wx/bmpbndl.h>
#include <wx/control.h>

#include "ui/Theme.h"

namespace sudoku::ui {

// A rounded, palette-coloured button, because native buttons cannot be recoloured (on macOS in particular).
// It takes keyboard focus, is pressed with a click, Space or Return, and sends wxEVT_BUTTON.
//
// What it shows depends on what it was given: an icon above the label, an icon alone, a large label above a
// small caption, or just the label.
class FlatButton : public wxControl {
public:
    enum class Kind { Card, Muted, Primary };

    // `icon` is the body of a 24x24 stroke-only SVG, or empty.
    FlatButton(wxWindow* parent, const wxString& label, Kind kind, std::string icon = {});

    void setCaption(const wxString& caption);
    void setIcon(const std::string& icon);
    void setIconOnly() { iconOnly_ = true; }  // the label remains the accessible name
    void setChecked(bool checked);
    void setPalette(const Palette& palette);

    void SetLabel(const wxString& label) override;
    bool Enable(bool enable = true) override;

private:
    void onPaint(wxPaintEvent& event);
    void onLeftDown(wxMouseEvent& event);
    void onLeftUp(wxMouseEvent& event);
    void onKeyDown(wxKeyEvent& event);
    void press();
    void renderIcon(const wxColour& colour);

    Kind kind_;
    std::string icon_;
    wxString caption_;
    Palette palette_ = lightPalette();
    wxBitmapBundle bitmap_;
    wxColour bitmapColour_;
    bool iconOnly_ = false;
    bool checked_ = false;
    bool pressed_ = false;
    bool hovered_ = false;
};

}  // namespace sudoku::ui
