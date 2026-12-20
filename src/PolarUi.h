/******************************************************************************
 * Project:  OpenCPN
 * Purpose:  Polar Plugin - DPI, font and colour helpers shared by all dialogs
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 ***************************************************************************/

#ifndef POLAR_UI_H
#define POLAR_UI_H

#include <wx/wx.h>
#include <algorithm>
#include <cmath>

#include "ocpn_plugin.h"

#ifdef __OCPN__ANDROID__
#include <QGuiApplication>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QScreen>
#include <QString>
#include <QWidget>
#endif

namespace polar_ui {

// Device pixels per design pixel for the display that shows `window`.
// Desktop: a design pixel is a wx DIP (1/96 inch). wx 3.1+ does the work,
// including per-monitor DPI on Windows; GTK and macOS report 1.0 because
// they already work in logical pixels.
// Android: the private wxQt has no FromDIP, so use the Android convention
// instead: a design pixel is one dp (1/160 inch).
inline double ScaleFactor(wxWindow* window) {
#if defined(__OCPN__ANDROID__)
  (void)window;
  static double scale = 0.0;
  if (scale <= 0.0) {
    double dpi = 0.0;
    if (QScreen* screen = QGuiApplication::primaryScreen())
      dpi = screen->physicalDotsPerInch();
    if (dpi < 50.0) {
      // Fall back to the host's own measure of the display.
      int px = 0, py = 0;
      ::wxDisplaySize(&px, &py);
      const double mm = PlugInGetDisplaySizeMM();
      if (mm > 10.0 && px > 0) dpi = std::max(px, py) / (mm / 25.4);
    }
    scale = dpi > 0.0 ? std::max(1.0, dpi / 160.0) : 1.0;
  }
  return scale;
#elif wxCHECK_VERSION(3, 1, 0)
  return window ? window->FromDIP(1000) / 1000.0 : 1.0;
#else
  (void)window;
  return 1.0;
#endif
}

// Scale a design-pixel length to device pixels; never returns less than 1
// for a positive input, so hairlines stay visible.
inline int DIP(wxWindow* window, double value) {
  const int scaled = static_cast<int>(std::lround(value * ScaleFactor(window)));
  return (value > 0 && scaled < 1) ? 1 : scaled;
}

inline wxSize DIP(wxWindow* window, const wxSize& size) {
  return wxSize(size.x < 0 ? size.x : DIP(window, size.x),
                size.y < 0 ? size.y : DIP(window, size.y));
}

// The font OpenCPN uses for dialogs, already scaled by the host for the
// display and for the user's GUI scale setting (this matters on Android).
inline wxFont DialogFont(wxWindow* fallback) {
  wxFont font = GetOCPNGUIScaledFont_PlugIn(_("Dialog"));
  if (!font.IsOk() && fallback) font = fallback->GetFont();
  return font;
}

inline void ApplyFont(wxWindow* root, const wxFont& font) {
  if (!root || !font.IsOk()) return;
  root->SetFont(font);
  for (wxWindow* child : root->GetChildren()) ApplyFont(child, font);
}

inline wxColour HostColour(const wxString& name, const wxColour& fallback) {
  wxColour colour;
  if (GetGlobalColor(name, &colour) && colour.IsOk()) return colour;
  return fallback;
}

// Background and ink for the polar diagram. Android takes the OpenCPN
// day/dusk/night palette: the private wxQt's system colours are not those
// of the host theme. Desktop keeps the system window colours so dark
// desktop themes are honoured.
inline wxColour CanvasBackground() {
#ifdef __OCPN__ANDROID__
  return HostColour("DILG2", wxColour(255, 255, 255));
#else
  return wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
#endif
}

inline wxColour CanvasInk() {
#ifdef __OCPN__ANDROID__
  return HostColour("DILG3", wxColour(0, 0, 0));
#else
  return wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
#endif
}

#ifdef __OCPN__ANDROID__
inline QString QtColour(const wxColour& colour) {
  return QString::fromUtf8(colour.GetAsString(wxC2S_HTML_SYNTAX).utf8_str().data());
}

// The host applies an application-wide Qt style sheet that overrides the
// colours set through wx. A widget's own style sheet wins over it.
inline void StyleQt(wxWindow* window, const QString& sheet) {
  if (!window || !window->GetHandle()) return;
  window->GetHandle()->setAttribute(Qt::WA_StyledBackground, true);
  window->GetHandle()->setStyleSheet(sheet);
}
#endif

// A filled circle with an outline: the legend dots and the speed bullets.
// On Android the fill colour of a wx brush does not reach the wxQt painter
// for these circles (outlines draw, fills stay empty), so paint through the
// Qt painter behind the DC directly. Everything else keeps using wx.
inline void FillCircle(wxDC& dc, const wxPoint& centre, int radius,
                       const wxColour& fill, const wxColour& outline,
                       int penWidth) {
#ifdef __OCPN__ANDROID__
  QPainter* painter = static_cast<QPainter*>(dc.GetHandle());
  if (painter && painter->isActive()) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(QColor(outline.Red(), outline.Green(), outline.Blue()),
                         penWidth));
    painter->setBrush(QBrush(QColor(fill.Red(), fill.Green(), fill.Blue()),
                             Qt::SolidPattern));
    painter->drawEllipse(QPoint(centre.x, centre.y), radius, radius);
    painter->restore();
    return;
  }
#endif
  dc.SetPen(wxPen(outline, penWidth));
  dc.SetBrush(wxBrush(fill, wxBRUSHSTYLE_SOLID));
  dc.DrawCircle(centre, radius);
}

}  // namespace polar_ui

#endif  // POLAR_UI_H
