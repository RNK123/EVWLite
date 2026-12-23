#pragma once

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <algorithm>
#include <cmath>
#include <list>
#include <utility>

namespace evw {

inline qreal effectivePixmapDpr(qreal hintDpr = 0.0) {
    const qreal dpr = (hintDpr > 0.0)
        ? hintDpr
        : (qGuiApp ? qGuiApp->devicePixelRatio() : 1.0);
    return std::clamp(dpr, 1.0, 2.0);
}

namespace detail {

template <typename Key, typename Value, int MaxEntries>
class LruCache {
public:
    bool find(const Key& key, Value& out) {
        auto it = m_map.find(key);
        if (it == m_map.end()) return false;
        m_order.splice(m_order.begin(), m_order, it.value().second);
        out = it.value().first;
        return true;
    }

    void insert(const Key& key, const Value& value) {
        auto it = m_map.find(key);
        if (it != m_map.end()) {
            it.value().first = value;
            m_order.splice(m_order.begin(), m_order, it.value().second);
            return;
        }
        while (m_map.size() >= MaxEntries && !m_order.empty()) {
            m_map.remove(m_order.back());
            m_order.pop_back();
        }
        m_order.push_front(key);
        m_map.insert(key, {value, m_order.begin()});
    }

private:
    std::list<Key> m_order;
    QHash<Key, std::pair<Value, typename std::list<Key>::iterator>> m_map;
};

struct RoundedPixmapKey {
    qint64 srcKey;
    int width;
    int height;
    int radius;
    int dprPct;
    bool operator==(const RoundedPixmapKey& o) const = default;
    friend size_t qHash(const RoundedPixmapKey& k, size_t seed = 0) noexcept {
        return qHashMulti(seed, k.srcKey, k.width, k.height, k.radius, k.dprPct);
    }
};

struct AvatarPixmapKey {
    qint64 srcKey;
    int diameter;
    QRgb borderRgba;
    int borderWidth10;
    int opacityPct;
    int dprPct;
    bool operator==(const AvatarPixmapKey& o) const = default;
    friend size_t qHash(const AvatarPixmapKey& k, size_t seed = 0) noexcept {
        return qHashMulti(seed, k.srcKey, k.diameter, k.borderRgba,
                          k.borderWidth10, k.opacityPct, k.dprPct);
    }
};

} // namespace detail

inline QRect computeAspectCropRect(const QSize& srcSize, const QSize& dstSize, double verticalBias = 0.5) {
    if (srcSize.isEmpty() || dstSize.isEmpty()) return QRect(QPoint(0, 0), srcSize);
    const double srcAspect = static_cast<double>(srcSize.width()) / static_cast<double>(srcSize.height());
    const double dstAspect = static_cast<double>(dstSize.width()) / static_cast<double>(dstSize.height());
    int cropW = srcSize.width();
    int cropH = srcSize.height();
    if (srcAspect > dstAspect) {
        cropW = std::clamp(static_cast<int>(std::lround(srcSize.height() * dstAspect)), 1, srcSize.width());
    } else if (srcAspect < dstAspect) {
        cropH = std::clamp(static_cast<int>(std::lround(srcSize.width() / dstAspect)), 1, srcSize.height());
    }
    const int x = std::max(0, (srcSize.width() - cropW) / 2);
    const int y = std::clamp(static_cast<int>(std::lround((srcSize.height() - cropH) * verticalBias)),
                             0, std::max(0, srcSize.height() - cropH));
    return QRect(x, y, cropW, cropH);
}

inline QPixmap roundedRectPixmap(const QPixmap& src, const QSize& target, int radius, qreal hintDpr = 0.0) {
    if (src.isNull() || target.isEmpty()) return src;
    const qreal dpr = effectivePixmapDpr(hintDpr);
    const bool cacheable = (target.width() <= 1024 && target.height() <= 1024);
    static detail::LruCache<detail::RoundedPixmapKey, QPixmap, 256> s_roundedCache;
    const detail::RoundedPixmapKey key{src.cacheKey(), target.width(), target.height(),
                                       radius, static_cast<int>(std::lround(dpr * 100))};
    if (cacheable) {
        QPixmap cached;
        if (s_roundedCache.find(key, cached)) return cached;
    }

    const QSize hiTarget(std::max(1, static_cast<int>(std::lround(target.width() * dpr))),
                         std::max(1, static_cast<int>(std::lround(target.height() * dpr))));
    // Crop in source space first so SmoothTransformation only scales visible pixels.
    const QRect srcCrop = computeAspectCropRect(src.size(), hiTarget, 0.5);
    QPixmap cropped = (srcCrop.size() == src.size() && src.size() == hiTarget)
        ? src
        : ((srcCrop.size() == src.size())
            ? src.scaled(hiTarget, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            : src.copy(srcCrop).scaled(hiTarget, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));

    if (radius <= 0) {
        cropped.setDevicePixelRatio(dpr);
        if (cacheable) s_roundedCache.insert(key, cropped);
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
    if (cacheable) s_roundedCache.insert(key, out);
    return out;
}

inline QPixmap circularAvatarPixmap(const QPixmap& src, int diameter, const QColor& borderColor, qreal borderWidth, qreal opacity = 1.0, qreal hintDpr = 0.0) {
    if (src.isNull() || diameter <= 0) return {};
    const qreal dpr = effectivePixmapDpr(hintDpr);
    const bool cacheable = (diameter <= 512);
    static detail::LruCache<detail::AvatarPixmapKey, QPixmap, 384> s_avatarCache;
    const detail::AvatarPixmapKey key{src.cacheKey(), diameter, borderColor.rgba(),
                                      static_cast<int>(std::lround(borderWidth * 10)),
                                      static_cast<int>(std::lround(opacity * 100)),
                                      static_cast<int>(std::lround(dpr * 100))};
    if (cacheable) {
        QPixmap cached;
        if (s_avatarCache.find(key, cached)) return cached;
    }

    const int hiSize = std::max(2, static_cast<int>(std::lround(diameter * dpr)));
    const qreal inset = borderWidth * 0.5;
    const QRectF circleRect(inset, inset, diameter - borderWidth, diameter - borderWidth);
    const int innerHi = std::max(2, static_cast<int>(std::lround((diameter - borderWidth) * dpr)));

    // Top-biased vertical crop (0.2) so athlete heads/faces are never clipped.
    const QSize innerTarget(innerHi, innerHi);
    const QRect srcCrop = computeAspectCropRect(src.size(), innerTarget, 0.2);
    const QPixmap cropped = (srcCrop.size() == src.size() && src.size() == innerTarget)
        ? src
        : ((srcCrop.size() == src.size())
            ? src.scaled(innerTarget, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            : src.copy(srcCrop).scaled(innerTarget, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));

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
    if (cacheable) s_avatarCache.insert(key, out);
    return out;
}

namespace detail {
struct InitialsKey {
    QString initials;
    int diameter;
    QRgb borderRgba;
    int borderWidth10;
    QRgb textRgba;
    int opacityPct;
    int dprPct;
    bool operator==(const InitialsKey& o) const {
        return diameter == o.diameter && borderRgba == o.borderRgba &&
               borderWidth10 == o.borderWidth10 && textRgba == o.textRgba &&
               opacityPct == o.opacityPct && dprPct == o.dprPct &&
               initials == o.initials;
    }
    friend size_t qHash(const InitialsKey& k, size_t seed = 0) noexcept {
        return qHashMulti(seed, k.initials, k.diameter, k.borderRgba,
                          k.borderWidth10, k.textRgba, k.opacityPct, k.dprPct);
    }
};
} // namespace detail

inline QPixmap circularInitialsPixmap(const QString& initials, int diameter, const QColor& borderColor, qreal borderWidth, const QColor& textColor, qreal opacity = 1.0, qreal hintDpr = 0.0) {
    if (diameter <= 0) return {};
    const qreal dpr = effectivePixmapDpr(hintDpr);
    static detail::LruCache<detail::InitialsKey, QPixmap, 256> s_cache;
    const detail::InitialsKey key{initials, diameter, borderColor.rgba(), static_cast<int>(borderWidth * 10),
                                  textColor.rgba(), static_cast<int>(opacity * 100),
                                  static_cast<int>(std::lround(dpr * 100))};
    QPixmap cached;
    if (s_cache.find(key, cached)) return cached;

    const int hiSize = std::max(2, static_cast<int>(std::lround(diameter * dpr)));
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
