#pragma once

#include <cstdint>

#ifdef QT_GUI_LIB
#include "ui/Palette.h"
#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <algorithm>
#include <cmath>
#include <list>
#include <utility>

namespace evw {

// ── Crisp QPainter Vector Icons ──

enum class UiIcon : std::uint8_t {
    LiveTv,
    Calendar,
    Search,
    Refresh,
    Play,
    Pause,
    ChevronDown,
    Shield,
    Crown,
    Close,
    VolumeOn,
    VolumeOff,
    FullscreenEnter,
    FullscreenExit,
    ExternalArrow,
    User,
    ErrorCircle,
    Settings,
    ChevronLeft,
    ChevronRight,
    LogOut,
    Trash,
    Keyboard,
    Info,
    Download,
    Clock,
    Home,
    Ticket,
    CheckCircle,
    Warning,
    Filter,
    Star,
    Lock,
    Spinner
};

inline QPixmap renderVectorIconPixmap(UiIcon icon, const QColor& color, int size = 18) {
    const qreal dpr = std::clamp(qGuiApp ? qGuiApp->devicePixelRatio() : 1.0, 1.0, 2.0);
    const int clampedSize = std::clamp(size, 1, 256);
    const std::uint8_t dprBucket = static_cast<std::uint8_t>(std::lround(dpr * 10.0));
    constexpr int kMaxIconCache = 256;
    static std::list<quint64> s_lruOrder;
    static QHash<quint64, std::pair<QPixmap, std::list<quint64>::iterator>> s_iconCache;
    const quint64 cacheKey = (static_cast<quint64>(static_cast<std::uint8_t>(icon)) << 56)
                           | (static_cast<quint64>(dprBucket) << 48)
                           | (static_cast<quint64>(static_cast<std::uint16_t>(clampedSize)) << 32)
                           | static_cast<quint64>(color.rgba());
    if (auto it = s_iconCache.find(cacheKey); it != s_iconCache.end()) {
        s_lruOrder.splice(s_lruOrder.begin(), s_lruOrder, it.value().second);
        return it.value().first;
    }
    while (s_iconCache.size() >= kMaxIconCache && !s_lruOrder.empty()) {
        s_iconCache.remove(s_lruOrder.back());
        s_lruOrder.pop_back();
    }

    const int pxSize = std::max(1, static_cast<int>(std::ceil(clampedSize * dpr)));
    QPixmap pm(pxSize, pxSize);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(clampedSize / 24.0, clampedSize / 24.0);

    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (icon) {
    case UiIcon::LiveTv: {
        static const QPolygonF kTri{QPointF(10.0, 9.6), QPointF(10.0, 15.4), QPointF(15.2, 12.5)};
        p.drawRoundedRect(QRectF(2.5, 6.0, 19.0, 13.0), 2.8, 2.8);
        p.drawLine(QPointF(8.0, 21.5), QPointF(16.0, 21.5));
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(kTri);
        break;
    }
    case UiIcon::Calendar: {
        p.drawRoundedRect(QRectF(3.0, 4.5, 18.0, 16.5), 2.5, 2.5);
        p.drawLine(QPointF(3.0, 9.5), QPointF(21.0, 9.5));
        p.drawLine(QPointF(8.0, 2.5), QPointF(8.0, 6.2));
        p.drawLine(QPointF(16.0, 2.5), QPointF(16.0, 6.2));
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(8.5, 13.5), 1.2, 1.2);
        p.drawEllipse(QPointF(12.0, 13.5), 1.2, 1.2);
        p.drawEllipse(QPointF(15.5, 13.5), 1.2, 1.2);
        p.drawEllipse(QPointF(8.5, 17.0), 1.2, 1.2);
        p.drawEllipse(QPointF(12.0, 17.0), 1.2, 1.2);
        break;
    }
    case UiIcon::Search: {
        p.drawEllipse(QPointF(10.8, 10.8), 6.5, 6.5);
        p.drawLine(QPointF(15.6, 15.6), QPointF(20.5, 20.5));
        break;
    }
    case UiIcon::Refresh: {
        static const QPolygonF kHead{QPointF(17.2, 3.8), QPointF(20.6, 7.4), QPointF(15.6, 8.4)};
        p.drawArc(QRectF(4.0, 4.0, 16.0, 16.0), 40 * 16, 285 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(kHead);
        break;
    }
    case UiIcon::Play: {
        static const QPolygonF kTri{QPointF(7.2, 4.8), QPointF(7.2, 19.2), QPointF(19.2, 12.0)};
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(kTri);
        break;
    }
    case UiIcon::Pause: {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRoundedRect(QRectF(6.5, 5.0, 4.0, 14.0), 1.3, 1.3);
        p.drawRoundedRect(QRectF(13.5, 5.0, 4.0, 14.0), 1.3, 1.3);
        break;
    }
    case UiIcon::ChevronDown: {
        p.drawLine(QPointF(6.0, 9.0), QPointF(12.0, 15.5));
        p.drawLine(QPointF(12.0, 15.5), QPointF(18.0, 9.0));
        break;
    }
    case UiIcon::Shield: {
        static const QPainterPath kShield = []() {
            QPainterPath sh;
            sh.moveTo(12.0, 2.8);
            sh.lineTo(19.5, 5.8);
            sh.lineTo(19.5, 11.8);
            sh.cubicTo(19.5, 16.5, 16.2, 19.8, 12.0, 21.4);
            sh.cubicTo(7.8, 19.8, 4.5, 16.5, 4.5, 11.8);
            sh.lineTo(4.5, 5.8);
            sh.closeSubpath();
            return sh;
        }();
        p.drawPath(kShield);
        p.drawLine(QPointF(8.8, 12.2), QPointF(11.0, 14.4));
        p.drawLine(QPointF(11.0, 14.4), QPointF(15.6, 9.6));
        break;
    }
    case UiIcon::Crown: {
        static const QPolygonF kCrown{
            QPointF(3.0, 17.5), QPointF(4.8, 7.5), QPointF(9.2, 12.0),
            QPointF(12.0, 5.5), QPointF(14.8, 12.0), QPointF(19.2, 7.5), QPointF(21.0, 17.5)
        };
        p.setBrush(QColor(color.red(), color.green(), color.blue(), 48));
        p.drawPolygon(kCrown);
        p.drawLine(QPointF(3.5, 20.0), QPointF(20.5, 20.0));
        break;
    }
    case UiIcon::Close: {
        p.drawLine(QPointF(6.0, 6.0), QPointF(18.0, 18.0));
        p.drawLine(QPointF(18.0, 6.0), QPointF(6.0, 18.0));
        break;
    }
    case UiIcon::VolumeOn: {
        static const QPolygonF kSpeaker{
            QPointF(4.0, 9.5), QPointF(8.0, 9.5), QPointF(12.8, 5.5),
            QPointF(12.8, 18.5), QPointF(8.0, 14.5), QPointF(4.0, 14.5)
        };
        p.setBrush(color);
        p.drawPolygon(kSpeaker);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(13.0, 8.2, 4.8, 7.6), -52 * 16, 104 * 16);
        p.drawArc(QRectF(14.2, 5.4, 7.2, 13.2), -52 * 16, 104 * 16);
        break;
    }
    case UiIcon::VolumeOff: {
        static const QPolygonF kSpeaker{
            QPointF(4.0, 9.5), QPointF(8.0, 9.5), QPointF(12.8, 5.5),
            QPointF(12.8, 18.5), QPointF(8.0, 14.5), QPointF(4.0, 14.5)
        };
        p.setBrush(color);
        p.drawPolygon(kSpeaker);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(16.0, 9.0), QPointF(21.0, 15.0));
        p.drawLine(QPointF(21.0, 9.0), QPointF(16.0, 15.0));
        break;
    }
    case UiIcon::FullscreenEnter: {
        p.drawLine(QPointF(4.0, 9.0), QPointF(4.0, 4.0));
        p.drawLine(QPointF(4.0, 4.0), QPointF(9.0, 4.0));
        p.drawLine(QPointF(15.0, 4.0), QPointF(20.0, 4.0));
        p.drawLine(QPointF(20.0, 4.0), QPointF(20.0, 9.0));
        p.drawLine(QPointF(4.0, 15.0), QPointF(4.0, 20.0));
        p.drawLine(QPointF(4.0, 20.0), QPointF(9.0, 20.0));
        p.drawLine(QPointF(15.0, 20.0), QPointF(20.0, 20.0));
        p.drawLine(QPointF(20.0, 20.0), QPointF(20.0, 15.0));
        break;
    }
    case UiIcon::FullscreenExit: {
        p.drawLine(QPointF(9.0, 4.0), QPointF(9.0, 9.0));
        p.drawLine(QPointF(9.0, 9.0), QPointF(4.0, 9.0));
        p.drawLine(QPointF(15.0, 4.0), QPointF(15.0, 9.0));
        p.drawLine(QPointF(15.0, 9.0), QPointF(20.0, 9.0));
        p.drawLine(QPointF(9.0, 20.0), QPointF(9.0, 15.0));
        p.drawLine(QPointF(9.0, 15.0), QPointF(4.0, 15.0));
        p.drawLine(QPointF(15.0, 20.0), QPointF(15.0, 15.0));
        p.drawLine(QPointF(15.0, 15.0), QPointF(20.0, 15.0));
        break;
    }
    case UiIcon::ExternalArrow: {
        p.drawLine(QPointF(5.5, 12.0), QPointF(18.5, 12.0));
        p.drawLine(QPointF(12.5, 6.0), QPointF(18.5, 12.0));
        p.drawLine(QPointF(12.5, 18.0), QPointF(18.5, 12.0));
        break;
    }
    case UiIcon::User: {
        static const QPainterPath kBody = []() {
            QPainterPath body;
            body.moveTo(4.8, 20.0);
            body.cubicTo(4.8, 15.8, 8.0, 14.0, 12.0, 14.0);
            body.cubicTo(16.0, 14.0, 19.2, 15.8, 19.2, 20.0);
            return body;
        }();
        p.drawEllipse(QPointF(12.0, 8.2), 3.8, 3.8);
        p.drawPath(kBody);
        break;
    }
    case UiIcon::ErrorCircle: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.5, 8.5);
        p.drawLine(QPointF(12.0, 7.8), QPointF(12.0, 13.0));
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(12.0, 16.4), 1.2, 1.2);
        break;
    }
    case UiIcon::Settings: {
        static const QPointF kRays[8][2] = {
            {QPointF(18.4, 12.0), QPointF(20.8, 12.0)},
            {QPointF(16.5255, 16.5255), QPointF(18.2225, 18.2225)},
            {QPointF(12.0, 18.4), QPointF(12.0, 20.8)},
            {QPointF(7.4745, 16.5255), QPointF(5.7775, 18.2225)},
            {QPointF(5.6, 12.0), QPointF(3.2, 12.0)},
            {QPointF(7.4745, 7.4745), QPointF(5.7775, 5.7775)},
            {QPointF(12.0, 5.6), QPointF(12.0, 3.2)},
            {QPointF(16.5255, 7.4745), QPointF(18.2225, 5.7775)},
        };
        p.drawEllipse(QPointF(12.0, 12.0), 3.2, 3.2);
        for (const auto& ray : kRays) {
            p.drawLine(ray[0], ray[1]);
        }
        p.drawEllipse(QPointF(12.0, 12.0), 6.4, 6.4);
        break;
    }
    case UiIcon::ChevronLeft: {
        p.drawLine(QPointF(15.0, 5.5), QPointF(8.5, 12.0));
        p.drawLine(QPointF(8.5, 12.0), QPointF(15.0, 18.5));
        break;
    }
    case UiIcon::ChevronRight: {
        p.drawLine(QPointF(9.0, 5.5), QPointF(15.5, 12.0));
        p.drawLine(QPointF(15.5, 12.0), QPointF(9.0, 18.5));
        break;
    }
    case UiIcon::LogOut: {
        static const QPainterPath kDoor = []() {
            QPainterPath door;
            door.moveTo(10.0, 4.0);
            door.lineTo(5.0, 4.0);
            door.lineTo(5.0, 20.0);
            door.lineTo(10.0, 20.0);
            return door;
        }();
        p.drawPath(kDoor);
        p.drawLine(QPointF(10.0, 12.0), QPointF(20.0, 12.0));
        p.drawLine(QPointF(16.0, 8.0), QPointF(20.0, 12.0));
        p.drawLine(QPointF(16.0, 16.0), QPointF(20.0, 12.0));
        break;
    }
    case UiIcon::Trash: {
        static const QPainterPath kBin = []() {
            QPainterPath bin;
            bin.moveTo(6.0, 6.5);
            bin.lineTo(7.2, 20.0);
            bin.lineTo(16.8, 20.0);
            bin.lineTo(18.0, 6.5);
            return bin;
        }();
        p.drawLine(QPointF(4.0, 6.5), QPointF(20.0, 6.5));
        p.drawLine(QPointF(9.5, 6.5), QPointF(9.5, 4.0));
        p.drawLine(QPointF(9.5, 4.0), QPointF(14.5, 4.0));
        p.drawLine(QPointF(14.5, 4.0), QPointF(14.5, 6.5));
        p.drawPath(kBin);
        p.drawLine(QPointF(10.2, 10.0), QPointF(10.5, 16.5));
        p.drawLine(QPointF(13.8, 10.0), QPointF(13.5, 16.5));
        break;
    }
    case UiIcon::Keyboard: {
        p.drawRoundedRect(QRectF(2.5, 6.0, 19.0, 12.0), 2.5, 2.5);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        for (int i = 0; i < 5; ++i) {
            p.drawRoundedRect(QRectF(5.0 + i * 3.0, 8.8, 1.8, 1.8), 0.4, 0.4);
        }
        p.drawRoundedRect(QRectF(7.5, 13.6, 9.0, 1.8), 0.6, 0.6);
        break;
    }
    case UiIcon::Info: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.5, 8.5);
        p.drawLine(QPointF(12.0, 11.0), QPointF(12.0, 16.4));
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(12.0, 7.8), 1.2, 1.2);
        break;
    }
    case UiIcon::Download: {
        static const QPainterPath kTray = []() {
            QPainterPath tray;
            tray.moveTo(4.5, 16.5);
            tray.lineTo(4.5, 19.5);
            tray.lineTo(19.5, 19.5);
            tray.lineTo(19.5, 16.5);
            return tray;
        }();
        p.drawLine(QPointF(12.0, 4.0), QPointF(12.0, 15.0));
        p.drawLine(QPointF(7.5, 11.0), QPointF(12.0, 15.5));
        p.drawLine(QPointF(16.5, 11.0), QPointF(12.0, 15.5));
        p.drawPath(kTray);
        break;
    }
    case UiIcon::Clock: {
        p.drawEllipse(QPointF(12.0, 12.0), 9.0, 9.0);
        p.drawLine(QPointF(12.0, 7.0), QPointF(12.0, 12.0));
        p.drawLine(QPointF(12.0, 12.0), QPointF(15.5, 14.2));
        break;
    }
    case UiIcon::Home: {
        QPainterPath roof;
        roof.moveTo(3.5, 11.5);
        roof.lineTo(12.0, 4.0);
        roof.lineTo(20.5, 11.5);
        p.drawPath(roof);
        QPainterPath body;
        body.moveTo(6.0, 10.0);
        body.lineTo(6.0, 19.5);
        body.lineTo(18.0, 19.5);
        body.lineTo(18.0, 10.0);
        p.drawPath(body);
        break;
    }
    case UiIcon::Ticket: {
        QPainterPath t;
        t.addRoundedRect(QRectF(3.0, 7.0, 18.0, 10.0), 2.0, 2.0);
        p.drawPath(t);
        p.setPen(QPen(color, 1.8, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(9.0, 7.5), QPointF(9.0, 16.5));
        p.setPen(pen);
        break;
    }
    case UiIcon::CheckCircle: {
        p.drawEllipse(QPointF(12.0, 12.0), 9.0, 9.0);
        QPainterPath chk;
        chk.moveTo(8.2, 12.4);
        chk.lineTo(10.8, 15.0);
        chk.lineTo(16.0, 9.2);
        p.drawPath(chk);
        break;
    }
    case UiIcon::Warning: {
        QPainterPath tri;
        tri.moveTo(12.0, 3.8);
        tri.lineTo(21.0, 19.6);
        tri.lineTo(3.0, 19.6);
        tri.closeSubpath();
        p.drawPath(tri);
        p.drawLine(QPointF(12.0, 9.8), QPointF(12.0, 14.0));
        p.setBrush(color);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(12.0, 16.8), 1.15, 1.15);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        break;
    }
    case UiIcon::Filter: {
        QPainterPath flt;
        flt.moveTo(4.0, 5.5);
        flt.lineTo(20.0, 5.5);
        flt.lineTo(14.0, 12.5);
        flt.lineTo(14.0, 19.0);
        flt.lineTo(10.0, 17.0);
        flt.lineTo(10.0, 12.5);
        flt.closeSubpath();
        p.drawPath(flt);
        break;
    }
    case UiIcon::Star: {
        QPainterPath st;
        for (int i = 0; i < 10; ++i) {
            const double ang = -M_PI / 2.0 + i * M_PI / 5.0;
            const double rad = (i % 2 == 0) ? 9.0 : 4.0;
            const QPointF pt(12.0 + rad * std::cos(ang), 12.0 + rad * std::sin(ang));
            if (i == 0) st.moveTo(pt); else st.lineTo(pt);
        }
        st.closeSubpath();
        p.drawPath(st);
        break;
    }
    case UiIcon::Lock: {
        p.drawRoundedRect(QRectF(5.5, 10.5, 13.0, 9.5), 2.0, 2.0);
        p.drawArc(QRectF(8.0, 4.5, 8.0, 11.0), 0, 180 * 16);
        break;
    }
    case UiIcon::Spinner: {
        p.drawArc(QRectF(4.0, 4.0, 16.0, 16.0), 40 * 16, 260 * 16);
        break;
    }
    default:
        break;
    }
    s_lruOrder.push_front(cacheKey);
    s_iconCache.insert(cacheKey, {pm, s_lruOrder.begin()});
    return pm;
}

inline QIcon makeVectorIcon(UiIcon icon, const QColor& color, int size = 18) {
    return QIcon(renderVectorIconPixmap(icon, color, size));
}

// ── Gradient EVW Monogram Placeholder (no plain black boxes or "...") ──

namespace detail {
struct PlaceholderKey {
    int w;
    int h;
    int radius;
    int dprPct;
    QRgb bgRgba;
    QString label;
    bool operator==(const PlaceholderKey& o) const {
        return w == o.w && h == o.h && radius == o.radius && dprPct == o.dprPct &&
               bgRgba == o.bgRgba && label == o.label;
    }
    friend size_t qHash(const PlaceholderKey& k, size_t seed = 0) noexcept {
        return qHashMulti(seed, k.w, k.h, k.radius, k.dprPct, k.bgRgba, k.label);
    }
};
} // namespace detail

inline QPixmap createEvwPlaceholderPixmap(const QSize& target, int radius = 10, const QString& label = QStringLiteral("EVW")) {
    if (target.isEmpty()) return {};
    const qreal dpr = std::clamp(qGuiApp ? qGuiApp->devicePixelRatio() : 1.0, 1.0, 2.0);
    static QHash<detail::PlaceholderKey, QPixmap> s_placeholderCache;
    const QRgb bgToken = pal::surface().rgba();
    const detail::PlaceholderKey key{target.width(), target.height(), radius, static_cast<int>(std::lround(dpr * 100)), bgToken, label};
    if (auto it = s_placeholderCache.constFind(key); it != s_placeholderCache.constEnd()) {
        return it.value();
    }
    if (s_placeholderCache.size() > 64) s_placeholderCache.clear();

    const QSize hi(std::max(1, static_cast<int>(std::lround(target.width() * dpr))),
                   std::max(1, static_cast<int>(std::lround(target.height() * dpr))));
    QPixmap out(hi);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);

    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, target.width(), target.height()), radius, radius);
    p.setClipPath(clip);

    QLinearGradient bg(0, 0, target.width(), target.height());
    bg.setColorAt(0.0, QColor(0x0D, 0x16, 0x2C));
    bg.setColorAt(0.5, QColor(0x0E, 0x11, 0x18));
    bg.setColorAt(1.0, QColor(0x2A, 0x0B, 0x12));
    p.fillRect(QRectF(0, 0, target.width(), target.height()), bg);

    // East / West diagonal slashes
    p.setPen(QPen(pal::withAlpha(pal::east(), 46), 2.0));
    p.drawLine(QPointF(0, target.height() * 0.80), QPointF(target.width() * 0.42, target.height() * 0.05));
    p.setPen(QPen(pal::withAlpha(pal::west(), 46), 2.0));
    p.drawLine(QPointF(target.width() * 0.58, target.height() * 0.95), QPointF(target.width(), target.height() * 0.20));

    // Subtle inner border
    p.setPen(QPen(QColor(255, 255, 255, 16), 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(0.5, 0.5, target.width() - 1.0, target.height() - 1.0), radius, radius);

    // Monogram emblem
    const int minDim = std::min(target.width(), target.height());
    QFont f = p.font();
    f.setBold(true);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 2.5);
    f.setPixelSize(std::clamp(minDim / 6, 15, 28));
    f.setItalic(true);
    p.setFont(f);
    p.setPen(QColor(245, 247, 250, 78));
    p.drawText(QRectF(0, 0, target.width(), target.height()), Qt::AlignCenter, label);

    // East → West split underline below monogram
    const qreal barW = std::clamp(target.width() * 0.16, 24.0, 48.0);
    const qreal barY = target.height() * 0.5 + f.pixelSize() * 0.72;
    const qreal barX = (target.width() - barW) * 0.5;
    p.setPen(Qt::NoPen);
    p.setBrush(pal::withAlpha(pal::east(), 170));
    p.drawRect(QRectF(barX, barY, barW * 0.5, 3.0));
    p.setBrush(pal::withAlpha(pal::west(), 170));
    p.drawRect(QRectF(barX + barW * 0.5, barY, barW * 0.5, 3.0));

    s_placeholderCache.insert(key, out);
    return out;
}

} // namespace evw
#endif // QT_GUI_LIB
