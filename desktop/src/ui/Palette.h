#pragma once

// EVWLite "Sport dynamique" design tokens — East (blue) vs West (red).
// Shared by QSS (Theme.h) and QPainter-drawn widgets.

#include <QColor>
#include <QLinearGradient>
#include <QPointF>

namespace evw::pal {

// Surfaces
inline QColor bg()            { return QColor(0x06, 0x08, 0x0C); }
inline QColor surface()       { return QColor(0x0D, 0x11, 0x1A); }
inline QColor surfaceAlt()    { return QColor(0x16, 0x1B, 0x25); }
inline QColor surfaceHi()     { return QColor(0x1E, 0x25, 0x32); }
inline QColor border()        { return QColor(0x1E, 0x26, 0x36); }
inline QColor borderStrong()  { return QColor(0x33, 0x3D, 0x4F); }

// Layered surfaces for the premium broadcast-sports dark aesthetic.
// Deeper base -> card -> elevated, each one step lighter with a hairline specular top border.
inline QColor bgDeep()          { return QColor(0x09, 0x0C, 0x12); }
inline QColor surfaceElevated() { return QColor(0x14, 0x19, 0x23); }
inline QColor surfaceCard()     { return QColor(0x0D, 0x11, 0x1A); }
inline QColor borderSpecular()  { return QColor(255, 255, 255, 20); } // hairline top highlight rgba(255,255,255,20)

// West (red) / East (blue) ambient glows and the live accent.
inline QColor westGlow()   { return QColor(0xE8, 0x11, 0x2D); }
inline QColor eastGlow()   { return QColor(0x1E, 0x6B, 0xFF); }
inline QColor liveRed()    { return QColor(0xFF, 0x3B, 0x4E); }

// Text
inline QColor text()          { return QColor(0xF5, 0xF7, 0xFA); }
inline QColor textSecondary() { return QColor(0xC3, 0xCA, 0xD6); }
inline QColor muted()         { return QColor(0x8A, 0x94, 0xA6); }
inline QColor dim()           { return QColor(0x5C, 0x66, 0x78); }

// Brand
inline QColor west()          { return QColor(0xE8, 0x11, 0x2D); }
inline QColor westBright()    { return QColor(0xFF, 0x3B, 0x4E); }
inline QColor east()          { return QColor(0x1E, 0x6B, 0xFF); }
inline QColor eastBright()    { return QColor(0x4C, 0x8D, 0xFF); }
inline QColor gold()          { return QColor(0xFF, 0xB8, 0x1C); }
inline QColor goldSoft()      { return QColor(0xFF, 0xD1, 0x5C); }
inline QColor silver()        { return QColor(0xD5, 0xDB, 0xE5); }
inline QColor bronze()        { return QColor(0xE0, 0x8A, 0x3C); }
inline QColor successBright() { return QColor(0x4A, 0xDE, 0x80); }

inline QColor withAlpha(QColor c, int a) {
    c.setAlpha(a);
    return c;
}

// Signature East → West gradient between two points.
inline QLinearGradient brandGradient(const QPointF& from, const QPointF& to) {
    QLinearGradient g(from, to);
    g.setColorAt(0.0, east());
    g.setColorAt(1.0, west());
    return g;
}

// Vertical accent-glow gradient used behind hero cards / active tabs:
// a soft brand halo fading into the deep background.
inline QLinearGradient accentGlowGradient(const QPointF& from, const QPointF& to) {
    QLinearGradient g(from, to);
    g.setColorAt(0.0, withAlpha(eastGlow(), 150));
    g.setColorAt(0.52, withAlpha(westGlow(), 96));
    g.setColorAt(1.0, withAlpha(bg(), 0));
    return g;
}

} // namespace evw::pal
