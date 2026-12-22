#include "ui/FlatButton.h"

#include <memory>

#include <wx/dcbuffer.h>
#include <wx/geometry.h>
#include <wx/graphics.h>

namespace sudoku::ui {

namespace {

constexpr int kRadiusDip = 10;
constexpr int kIconDip = 18;

}  // namespace

FlatButton::FlatButton(wxWindow* parent, const wxString& label, Kind kind, std::string icon)
    : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE),
      kind_(kind),
      icon_(std::move(icon)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    wxControl::SetLabel(label);
    SetName(label);
    Bind(wxEVT_PAINT, &FlatButton::onPaint, this);
    Bind(wxEVT_LEFT_DOWN, &FlatButton::onLeftDown, this);
    Bind(wxEVT_LEFT_DCLICK, &FlatButton::onLeftDown, this);  // a quick second click is another press
    Bind(wxEVT_LEFT_UP, &FlatButton::onLeftUp, this);
    Bind(wxEVT_KEY_DOWN, &FlatButton::onKeyDown, this);
    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
        pressed_ = false;
        Refresh();
    });
    const auto redraw = [this](auto& event) {
        Refresh();
        event.Skip();
    };
    Bind(wxEVT_SET_FOCUS, redraw);
    Bind(wxEVT_KILL_FOCUS, redraw);
    Bind(wxEVT_SIZE, redraw);
    Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) {
        hovered_ = true;
        Refresh();
    });
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) {
        hovered_ = false;
        Refresh();
    });
}

void FlatButton::setCaption(const wxString& caption) {
    if (caption != caption_) {
        caption_ = caption;
        Refresh();
    }
}

void FlatButton::setIcon(const std::string& icon) {
    if (icon != icon_) {
        icon_ = icon;
        bitmap_ = wxBitmapBundle();
        Refresh();
    }
}

void FlatButton::setChecked(bool checked) {
    if (checked != checked_) {
        checked_ = checked;
        Refresh();
    }
}

void FlatButton::setPalette(const Palette& palette) {
    palette_ = palette;
    Refresh();
}

void FlatButton::SetLabel(const wxString& label) {
    if (label != GetLabel()) {
        wxControl::SetLabel(label);
        SetName(label);
        Refresh();
    }
}

bool FlatButton::Enable(bool enable) {
    const bool changed = wxControl::Enable(enable);
    if (changed) {
        Refresh();
    }
    return changed;
}

void FlatButton::press() {
    wxCommandEvent event(wxEVT_BUTTON, GetId());
    event.SetEventObject(this);
    ProcessWindowEvent(event);
}

void FlatButton::onLeftDown(wxMouseEvent&) {
    pressed_ = true;
    if (!HasCapture()) {
        CaptureMouse();
    }
    Refresh();
}

void FlatButton::onLeftUp(wxMouseEvent& event) {
    if (HasCapture()) {
        ReleaseMouse();
    }
    const bool clicked = pressed_ && GetClientRect().Contains(event.GetPosition());
    pressed_ = false;
    Refresh();
    if (clicked) {
        press();
    }
}

void FlatButton::onKeyDown(wxKeyEvent& event) {
    const int key = event.GetKeyCode();
    if (key == WXK_SPACE || key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
        press();
    } else {
        event.Skip();
    }
}

void FlatButton::renderIcon(const wxColour& colour) {
    if (bitmap_.IsOk() && colour == bitmapColour_) {
        return;
    }
    const std::string svg =
        "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' fill='none' "
        "stroke='" +
        colour.GetAsString(wxC2S_HTML_SYNTAX).ToStdString() +
        "' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>" + icon_ + "</svg>";
    bitmap_ = wxBitmapBundle::FromSVG(svg.c_str(), FromDIP(wxSize(kIconDip, kIconDip)));
    bitmapColour_ = colour;
}

void FlatButton::onPaint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(palette_.windowBackground));
    dc.Clear();
    const std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc) {
        return;
    }

    wxColour fill = kind_ == Kind::Card    ? palette_.controlFill
                    : kind_ == Kind::Muted ? palette_.mutedFill
                                           : palette_.primaryFill;
    wxColour text = kind_ == Kind::Primary ? palette_.primaryText : palette_.controlText;
    wxColour border = kind_ == Kind::Card ? palette_.controlBorder : fill;
    if (checked_) {
        fill = border = palette_.accent;
        text = palette_.accentText;
    }
    if (!IsThisEnabled()) {
        text = palette_.mutedText.ChangeLightness(palette_.windowBackground.GetLuminance() > 0.5 ? 145 : 75);
    } else if (pressed_ || hovered_) {
        const bool lightFill = fill.GetLuminance() > 0.5;
        fill = fill.ChangeLightness(lightFill ? (pressed_ ? 90 : 96) : (pressed_ ? 135 : 118));
    }

    const wxSize size = GetClientSize();
    const double w = size.x;
    const double h = size.y;
    gc->SetBrush(gc->CreateBrush(wxBrush(fill)));
    const bool focused = HasFocus();
    const double line = FromDIP(focused ? 2 : 1);
    gc->SetPen(gc->CreatePen(wxGraphicsPenInfo(focused ? palette_.focusRing : border).Width(line)));
    gc->DrawRoundedRectangle(line / 2, line / 2, w - line, h - line, FromDIP(kRadiusDip));

    const auto measure = [&](const wxString& s) {
        wxDouble textW = 0;
        wxDouble textH = 0;
        gc->GetTextExtent(s, &textW, &textH);
        return wxPoint2DDouble(textW, textH);
    };
    const auto setFont = [&](double scale, wxFontWeight weight, const wxColour& colour) {
        wxFont font = GetFont();
        font.SetFractionalPointSize(font.GetFractionalPointSize() * scale);
        font.SetWeight(weight);
        gc->SetFont(font, colour);
    };
    const auto centred = [&](const wxString& s, double top) {
        gc->DrawText(s, (w - measure(s).m_x) / 2, top);
    };

    if (!icon_.empty()) {
        renderIcon(text);
        const double side = FromDIP(kIconDip);
        const wxBitmap bitmap = bitmap_.GetBitmapFor(this);
        if (iconOnly_) {
            gc->DrawBitmap(bitmap, (w - side) / 2, (h - side) / 2, side, side);
            return;
        }
        setFont(0.9, wxFONTWEIGHT_MEDIUM, text);
        const double gap = FromDIP(3);
        const double top = (h - side - gap - measure(GetLabel()).m_y) / 2;
        gc->DrawBitmap(bitmap, (w - side) / 2, top, side, side);
        centred(GetLabel(), top + side + gap);
    } else if (!caption_.empty()) {
        setFont(1.7, wxFONTWEIGHT_SEMIBOLD, IsThisEnabled() ? palette_.accent : text);
        const double labelH = measure(GetLabel()).m_y;
        setFont(0.8, wxFONTWEIGHT_NORMAL, palette_.mutedText);
        const double top = (h - labelH - measure(caption_).m_y) / 2;
        centred(caption_, top + labelH);
        setFont(1.7, wxFONTWEIGHT_SEMIBOLD, IsThisEnabled() ? palette_.accent : text);
        centred(GetLabel(), top);
    } else {
        setFont(1.0, kind_ == Kind::Primary ? wxFONTWEIGHT_SEMIBOLD : wxFONTWEIGHT_MEDIUM, text);
        centred(GetLabel(), (h - measure(GetLabel()).m_y) / 2);
    }
}

}  // namespace sudoku::ui
