#pragma once

#include <QColor>
#include <QFont>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <algorithm>

namespace evw {

inline QPixmap roundedRectPixmap(const QPixmap& src, const QSize& target, int radius) {
    if (src.isNull() || target.isEmpty()) return src;
    constexpr qreal dpr = 2.0;
    const QSize hiTarget = target * dpr;
    const QPixmap scaled = src.scaled(hiTarget, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const int x = std::max(0, (scaled.width() - hiTarget.width()) / 2);
    const int y = std::max(0, (scaled.height() - hiTarget.height()) / 2);
    QPixmap cropped = scaled.copy(x, y, hiTarget.width(), hiTarget.height());

    if (radius <= 0) {
        cropped.setDevicePixelRatio(dpr);
        return cropped;
    }

    QPixmap out(hiTarget);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);

    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, target.width(), target.height()), radius, radius);
    p.setClipPath(path);
    p.drawPixmap(QRectF(0, 0, target.width(), target.height()), cropped, cropped.rect());
    return out;
}

inline QPixmap circularAvatarPixmap(const QPixmap& src, int diameter, const QColor& borderColor, qreal borderWidth, qreal opacity = 1.0) {
    if (src.isNull() || diameter <= 0) return {};
    constexpr qreal dpr = 2.0;
    const int hiSize = static_cast<int>(diameter * dpr);
    const qreal inset = borderWidth * 0.5;
    const QRectF circleRect(inset, inset, diameter - borderWidth, diameter - borderWidth);
    const int innerHi = std::max(2, static_cast<int>((diameter - borderWidth) * dpr));

    const QPixmap scaled = src.scaled(QSize(innerHi, innerHi), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const int x = std::max(0, (scaled.width() - innerHi) / 2);
    // Top-biased vertical crop so athlete heads/faces are never clipped.
    const int y = std::max(0, (scaled.height() - innerHi) / 5);
    const QPixmap cropped = scaled.copy(x, y, innerHi, innerHi);

    QPixmap out(hiSize, hiSize);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);

    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    QPainterPath clipPath;
    clipPath.addEllipse(circleRect);
    p.save();
    p.setClipPath(clipPath);
    p.fillRect(circleRect, QColor(0x15, 0x1C, 0x2C));
    p.setOpacity(opacity);
    p.drawPixmap(circleRect, cropped, cropped.rect());
    p.restore();

    if (borderWidth > 0.0) {
        p.setPen(QPen(borderColor, borderWidth));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(circleRect);
    }
    return out;
}

inline QPixmap circularInitialsPixmap(const QString& initials, int diameter, const QColor& borderColor, qreal borderWidth, const QColor& textColor, qreal opacity = 1.0) {
    if (diameter <= 0) return {};
    static QHash<QString, QPixmap> s_cache;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6")
        .arg(initials)
        .arg(diameter)
        .arg(borderColor.rgba(), 0, 16)
        .arg(static_cast<int>(borderWidth * 10))
        .arg(textColor.rgba(), 0, 16)
        .arg(static_cast<int>(opacity * 100));
    if (auto it = s_cache.constFind(key); it != s_cache.constEnd()) {
        return it.value();
    }
    if (s_cache.size() > 256) s_cache.clear();

    constexpr qreal dpr = 2.0;
    const int hiSize = static_cast<int>(diameter * dpr);
    const qreal inset = borderWidth * 0.5;
    const QRectF circleRect(inset, inset, diameter - borderWidth, diameter - borderWidth);

    QPixmap out(hiSize, hiSize);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);

    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(borderWidth > 0.0 ? QPen(borderColor, borderWidth) : Qt::NoPen);
    p.setBrush(QColor(0x15, 0x1C, 0x2C));
    p.drawEllipse(circleRect);

    p.setOpacity(opacity);
    p.setPen(textColor);
    QFont f = p.font();
    f.setPixelSize(std::max(11, diameter / 3));
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(0, 0, diameter, diameter), Qt::AlignCenter, initials);
    s_cache.insert(key, out);
    return out;
}

} // namespace evw
