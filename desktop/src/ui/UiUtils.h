#pragma once

#include <QHash>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <cstdint>

#ifdef QT_GUI_LIB
#include "ui/Palette.h"
#include <QColor>
#include <QFont>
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
#include <algorithm>
#include <cmath>
#endif

#ifdef QT_WIDGETS_LIB
#include <QAbstractButton>
#include <QComboBox>
#include <QElapsedTimer>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOption>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>
#include <functional>
#endif

namespace evw {

// ── Pure formatting helpers (testable without QtWidgets / QApplication) ──

inline QString cleanDateSubtitle(const QString& raw) {
    QString s = raw.simplified();
    if (s.isEmpty()) return {};

    static const QRegularExpression edgeSepRe(
        QStringLiteral("^[\\s·\\-–—|•,]+|[\\s·\\-–—|•,]+$"));
    static const QRegularExpression inlineIsoZRe(
        QStringLiteral("(\\d{1,2}:\\d{2}(?::\\d{2})?)\\s*[zZ](?=$|[\\s,·•|\\-–—])"));
    static const QRegularExpression inlineTzRe(
        QStringLiteral("(\\d{1,2}:\\d{2}(?::\\d{2})?)\\s+(?:UTC|GMT)(?=$|[\\s,·•|\\-–—])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression trailingTzRe(
        QStringLiteral("(?:[\\s·\\-–—|•,]+(?:z|utc|gmt))+$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression dupSepRe(
        QStringLiteral("\\s*[·•|]\\s*(?:[·•|]\\s*)+"));

    s.replace(inlineIsoZRe, QStringLiteral("\\1"));
    s.replace(inlineTzRe, QStringLiteral("\\1"));
    s.remove(edgeSepRe);
    s.remove(trailingTzRe);
    s.replace(dupSepRe, QStringLiteral(" · "));
    s.remove(edgeSepRe);
    s.remove(trailingTzRe);
    s.remove(edgeSepRe);
    return s.simplified();
}

inline QString normalizeAthleteName(const QString& name) {
    const QString decomp = name.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(decomp.size());
    for (const QChar c : decomp) {
        if (c.isLetterOrNumber() || c.isSpace()) {
            out.append(c.toLower());
        }
    }
    return out.simplified();
}

inline QString athleteInitials(const QString& name) {
    const QStringList rawParts = name.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (rawParts.isEmpty()) return QStringLiteral("?");

    auto stripPunct = [](const QString& token) {
        QString clean;
        clean.reserve(token.size());
        for (const QChar c : token) {
            if (c.isLetterOrNumber()) clean.append(c);
        }
        return clean;
    };

    QStringList allTokens;
    QStringList unquotedTokens;
    allTokens.reserve(rawParts.size());
    unquotedTokens.reserve(rawParts.size());
    bool inQuote = false;
    for (const QString& raw : rawParts) {
        const bool startsQ = raw.startsWith(QLatin1Char('"')) || raw.startsWith(QChar(0x00AB)) || raw.startsWith(QChar(0x201C));
        const bool endsQ = raw.endsWith(QLatin1Char('"')) || raw.endsWith(QChar(0x00BB)) || raw.endsWith(QChar(0x201D));
        const bool quoted = inQuote || startsQ;
        if (startsQ && !endsQ) inQuote = true;
        else if (inQuote && endsQ) inQuote = false;

        const QString clean = stripPunct(raw);
        if (clean.isEmpty()) continue;
        allTokens.append(clean);
        if (!quoted) unquotedTokens.append(clean);
    }

    const QStringList& parts = (unquotedTokens.size() >= 2) ? unquotedTokens : allTokens;
    if (parts.isEmpty()) return QStringLiteral("?");
    if (parts.size() == 1) return parts.first().left(2).toUpper();
    return (parts.first().left(1) + parts.last().left(1)).toUpper();
}

inline QString formatDivisionWithWeight(const QString& division,
                                        const QHash<QString, QString>& divisionWeights = {}) {
    QString trimmed = division.simplified();
    if (trimmed.isEmpty()) return {};
    const QString low = trimmed.toLower();
    if (low.contains(QLatin1String("kg")) || low.contains(QLatin1String("lb"))) {
        return trimmed;
    }

    // Exact match first, then longest matching key (tie-break lexicographically) for deterministic results
    if (const auto exact = divisionWeights.constFind(low);
        exact != divisionWeights.constEnd() && !exact.value().trimmed().isEmpty()) {
        return QStringLiteral("%1 · %2").arg(trimmed, exact.value().trimmed());
    }
    QString bestKey;
    QString bestVal;
    for (auto it = divisionWeights.cbegin(); it != divisionWeights.cend(); ++it) {
        const QString k = it.key().trimmed().toLower();
        const QString v = it.value().trimmed();
        if (k.isEmpty() || v.isEmpty()) continue;
        if (low == k) {
            return QStringLiteral("%1 · %2").arg(trimmed, v);
        }
        if (low.contains(k) || k.contains(low)) {
            if (k.size() > bestKey.size() || (k.size() == bestKey.size() && k < bestKey)) {
                bestKey = k;
                bestVal = v;
            }
        }
    }
    if (!bestVal.isEmpty()) {
        return QStringLiteral("%1 · %2").arg(trimmed, bestVal);
    }

    const bool isWomen = low.contains(QLatin1String("women")) || low.contains(QLatin1String("femme"));
    QString weight;
    if (low.contains(QLatin1String("super heavyweight"))) weight = isWomen ? QStringLiteral("80+ kg") : QStringLiteral("115+ kg");
    else if (low.contains(QLatin1String("light heavyweight"))) weight = QStringLiteral("105 kg");
    else if (low.contains(QLatin1String("heavyweight"))) weight = isWomen ? QStringLiteral("80+ kg") : QStringLiteral("115 kg");
    else if (low.contains(QLatin1String("middleweight"))) weight = isWomen ? QStringLiteral("70 kg") : QStringLiteral("95 kg");
    else if (low.contains(QLatin1String("welterweight"))) weight = QStringLiteral("85 kg");
    else if (low.contains(QLatin1String("lightweight"))) weight = isWomen ? QStringLiteral("60 kg") : QStringLiteral("77 kg");
    else if (low.contains(QLatin1String("featherweight"))) weight = QStringLiteral("70 kg");
    return weight.isEmpty() ? trimmed : QStringLiteral("%1 · %2").arg(trimmed, weight);
}

inline QString localizePortalActionLabel(const QString& rawLabel, const QString& kind) {
    QString trimmed = rawLabel.simplified();
    const QString low = trimmed.toLower();
    if (kind == QLatin1String("buy") ||
        low == QLatin1String("buy ticket") ||
        low == QLatin1String("buy tickets") ||
        low == QLatin1String("buy ppv") ||
        low == QLatin1String("buy now") ||
        low == QLatin1String("purchase")) {
        return QStringLiteral("Acheter le PPV");
    }
    if (kind == QLatin1String("signin") ||
        low == QLatin1String("sign in") ||
        low == QLatin1String("log in") ||
        low == QLatin1String("login")) {
        return QStringLiteral("Se connecter");
    }
    if (low == QLatin1String("watch now") ||
        low == QLatin1String("watch") ||
        low == QLatin1String("watch live") ||
        low == QLatin1String("play") ||
        low == QLatin1String("enter stream")) {
        return QStringLiteral("Regarder");
    }
    if (low == QLatin1String("resume") ||
        low == QLatin1String("continue") ||
        low == QLatin1String("continue watching")) {
        return QStringLiteral("Reprendre");
    }
    if (low == QLatin1String("rewatch") || low == QLatin1String("watch replay")) {
        return QStringLiteral("Regarder le replay");
    }
    if (low == QLatin1String("sign up") || low == QLatin1String("register") || low == QLatin1String("create account")) {
        return QStringLiteral("Créer un compte");
    }
    if (low == QLatin1String("subscribe")) {
        return QStringLiteral("S'abonner");
    }
    if (low == QLatin1String("share")) {
        return QStringLiteral("Partager");
    }
    if (low == QLatin1String("read more")) {
        return QStringLiteral("Lire plus");
    }
    if (low == QLatin1String("read less")) {
        return QStringLiteral("Lire moins");
    }
    if (kind == QLatin1String("watch") && trimmed.isEmpty()) {
        return QStringLiteral("Regarder");
    }
    return trimmed;
}

#ifdef QT_GUI_LIB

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
    Info
};

inline QPixmap renderVectorIconPixmap(UiIcon icon, const QColor& color, int size = 18) {
    static QHash<quint64, QPixmap> s_iconCache;
    const quint64 cacheKey = (static_cast<quint64>(static_cast<std::uint8_t>(icon)) << 48)
                           | (static_cast<quint64>(static_cast<std::uint16_t>(std::clamp(size, 1, 256))) << 32)
                           | static_cast<quint64>(color.rgba());
    if (auto it = s_iconCache.constFind(cacheKey); it != s_iconCache.constEnd()) {
        return it.value();
    }
    if (s_iconCache.size() > 256) s_iconCache.clear();

    constexpr qreal dpr = 2.0;
    const int pxSize = static_cast<int>(std::ceil(size * dpr));
    QPixmap pm(pxSize, pxSize);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);

    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (icon) {
    case UiIcon::LiveTv: {
        p.drawRoundedRect(QRectF(2.5, 6.0, 19.0, 13.0), 2.8, 2.8);
        p.drawLine(QPointF(8.0, 21.5), QPointF(16.0, 21.5));
        QPolygonF tri;
        tri << QPointF(10.0, 9.6) << QPointF(10.0, 15.4) << QPointF(15.2, 12.5);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(tri);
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
        p.drawArc(QRectF(4.0, 4.0, 16.0, 16.0), 40 * 16, 285 * 16);
        QPolygonF head;
        head << QPointF(17.2, 3.8) << QPointF(20.6, 7.4) << QPointF(15.6, 8.4);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(head);
        break;
    }
    case UiIcon::Play: {
        QPolygonF tri;
        tri << QPointF(7.2, 4.8) << QPointF(7.2, 19.2) << QPointF(19.2, 12.0);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(tri);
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
        QPainterPath sh;
        sh.moveTo(12.0, 2.8);
        sh.lineTo(19.5, 5.8);
        sh.lineTo(19.5, 11.8);
        sh.cubicTo(19.5, 16.5, 16.2, 19.8, 12.0, 21.4);
        sh.cubicTo(7.8, 19.8, 4.5, 16.5, 4.5, 11.8);
        sh.lineTo(4.5, 5.8);
        sh.closeSubpath();
        p.drawPath(sh);
        p.drawLine(QPointF(8.8, 12.2), QPointF(11.0, 14.4));
        p.drawLine(QPointF(11.0, 14.4), QPointF(15.6, 9.6));
        break;
    }
    case UiIcon::Crown: {
        QPolygonF cr;
        cr << QPointF(3.0, 17.5)
           << QPointF(4.8, 7.5)
           << QPointF(9.2, 12.0)
           << QPointF(12.0, 5.5)
           << QPointF(14.8, 12.0)
           << QPointF(19.2, 7.5)
           << QPointF(21.0, 17.5);
        p.setBrush(QColor(color.red(), color.green(), color.blue(), 48));
        p.drawPolygon(cr);
        p.drawLine(QPointF(3.5, 20.0), QPointF(20.5, 20.0));
        break;
    }
    case UiIcon::Close: {
        p.drawLine(QPointF(6.0, 6.0), QPointF(18.0, 18.0));
        p.drawLine(QPointF(18.0, 6.0), QPointF(6.0, 18.0));
        break;
    }
    case UiIcon::VolumeOn: {
        QPolygonF spk;
        spk << QPointF(4.0, 9.5) << QPointF(8.0, 9.5) << QPointF(12.8, 5.5)
            << QPointF(12.8, 18.5) << QPointF(8.0, 14.5) << QPointF(4.0, 14.5);
        p.setBrush(color);
        p.drawPolygon(spk);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(13.0, 8.2, 4.8, 7.6), -52 * 16, 104 * 16);
        p.drawArc(QRectF(14.2, 5.4, 7.2, 13.2), -52 * 16, 104 * 16);
        break;
    }
    case UiIcon::VolumeOff: {
        QPolygonF spk;
        spk << QPointF(4.0, 9.5) << QPointF(8.0, 9.5) << QPointF(12.8, 5.5)
            << QPointF(12.8, 18.5) << QPointF(8.0, 14.5) << QPointF(4.0, 14.5);
        p.setBrush(color);
        p.drawPolygon(spk);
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
        p.drawEllipse(QPointF(12.0, 8.2), 3.8, 3.8);
        QPainterPath body;
        body.moveTo(4.8, 20.0);
        body.cubicTo(4.8, 15.8, 8.0, 14.0, 12.0, 14.0);
        body.cubicTo(16.0, 14.0, 19.2, 15.8, 19.2, 20.0);
        p.drawPath(body);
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
        p.drawEllipse(QPointF(12.0, 12.0), 3.2, 3.2);
        for (int i = 0; i < 8; ++i) {
            const double a = i * 3.14159265358979323846 / 4.0;
            p.drawLine(QPointF(12.0 + std::cos(a) * 6.4, 12.0 + std::sin(a) * 6.4),
                       QPointF(12.0 + std::cos(a) * 8.8, 12.0 + std::sin(a) * 8.8));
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
        QPainterPath door;
        door.moveTo(10.0, 4.0);
        door.lineTo(5.0, 4.0);
        door.lineTo(5.0, 20.0);
        door.lineTo(10.0, 20.0);
        p.drawPath(door);
        p.drawLine(QPointF(10.0, 12.0), QPointF(20.0, 12.0));
        p.drawLine(QPointF(16.0, 8.0), QPointF(20.0, 12.0));
        p.drawLine(QPointF(16.0, 16.0), QPointF(20.0, 12.0));
        break;
    }
    case UiIcon::Trash: {
        p.drawLine(QPointF(4.0, 6.5), QPointF(20.0, 6.5));
        p.drawLine(QPointF(9.5, 6.5), QPointF(9.5, 4.0));
        p.drawLine(QPointF(9.5, 4.0), QPointF(14.5, 4.0));
        p.drawLine(QPointF(14.5, 4.0), QPointF(14.5, 6.5));
        QPainterPath bin;
        bin.moveTo(6.0, 6.5);
        bin.lineTo(7.2, 20.0);
        bin.lineTo(16.8, 20.0);
        bin.lineTo(18.0, 6.5);
        p.drawPath(bin);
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
    }
    s_iconCache.insert(cacheKey, pm);
    return pm;
}

inline QIcon makeVectorIcon(UiIcon icon, const QColor& color, int size = 18) {
    return QIcon(renderVectorIconPixmap(icon, color, size));
}

// ── Gradient EVW Monogram Placeholder (no plain black boxes or "...") ──

inline QPixmap createEvwPlaceholderPixmap(const QSize& target, int radius = 10, const QString& label = QStringLiteral("EVW")) {
    if (target.isEmpty()) return {};
    static QHash<QString, QPixmap> s_placeholderCache;
    const QString key = QStringLiteral("%1x%2|%3|%4").arg(target.width()).arg(target.height()).arg(radius).arg(label);
    if (auto it = s_placeholderCache.constFind(key); it != s_placeholderCache.constEnd()) {
        return it.value();
    }
    if (s_placeholderCache.size() > 64) s_placeholderCache.clear();

    constexpr qreal dpr = 2.0;
    const QSize hi = target * dpr;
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

#endif // QT_GUI_LIB

#ifdef QT_WIDGETS_LIB

// ── Shared Layout Utility ──

inline void clearLayout(QLayout* lay, int keepTrailing = 0) {
    if (!lay) return;
    while (lay->count() > keepTrailing) {
        QLayoutItem* item = lay->takeAt(0);
        if (!item) break;
        if (QWidget* w = item->widget()) {
            w->hide();
            w->deleteLater();
        } else if (QLayout* sub = item->layout()) {
            clearLayout(sub, 0);
        }
        delete item;
    }
}

// ── ClickableCard: QSS-styled card supporting hover, focus, keyboard & clicked() signal ──

class ClickableCard : public QAbstractButton {
public:
    explicit ClickableCard(QWidget* parent = nullptr) : QAbstractButton(parent) {
        setObjectName(QStringLiteral("ClickableCard"));
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QStyleOption opt;
        opt.initFrom(this);
        if (isDown()) {
            opt.state |= QStyle::State_Sunken;
        }
        QPainter p(this);
        style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
    }
};

// ── EvwComboBox: QComboBox with crisp QPainter vector chevron (always visible under QSS) ──

class EvwComboBox : public QComboBox {
public:
    explicit EvwComboBox(QWidget* parent = nullptr) : QComboBox(parent) {
        setAttribute(Qt::WA_Hover, true);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QColor color = !isEnabled()
            ? pal::dim()
            : ((underMouse() || hasFocus()) ? pal::text() : pal::muted());
        const int sz = (width() <= 84) ? 11 : 13;
        const QPixmap chevron = renderVectorIconPixmap(UiIcon::ChevronDown, color, sz);
        const int dropW = (width() <= 84) ? 18 : 24;
        const int x = width() - (dropW + sz) / 2 - 2;
        const int y = (height() - sz) / 2;
        p.drawPixmap(x, y, chevron);
    }
};

// ── Compact Vertical Pill Helper ──

inline QLabel* makeCompactPill(const QString& text, const QString& objectName, QWidget* parent, int fixedHeight = 24) {
    auto* pill = new QLabel(text, parent);
    pill->setObjectName(objectName);
    pill->setAlignment(Qt::AlignCenter);
    pill->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    if (fixedHeight > 0) pill->setFixedHeight(fixedHeight);
    return pill;
}

// ── Reusable Skeleton & Empty/Error State Cards ──

inline QFrame* createSkeletonCard(QWidget* parent, int mediaHeight = 152, int lines = 2) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("SkeletonCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(12, 12, 12, 14);
    lay->setSpacing(10);

    if (mediaHeight > 0) {
        auto* media = new QFrame(card);
        media->setObjectName(QStringLiteral("SkeletonBlock"));
        media->setFixedHeight(mediaHeight);
        lay->addWidget(media);
    }

    for (int i = 0; i < lines; ++i) {
        auto* bar = new QFrame(card);
        bar->setObjectName(QStringLiteral("SkeletonBlock"));
        bar->setFixedHeight(i == 0 ? 15 : 11);
        if (i == lines - 1 && lines > 1) {
            auto* row = new QHBoxLayout();
            row->setContentsMargins(0, 0, 0, 0);
            row->addWidget(bar, 3);
            row->addStretch(2);
            lay->addLayout(row);
        } else {
            lay->addWidget(bar);
        }
    }
    return card;
}

inline QFrame* createStateCard(QWidget* parent,
                               UiIcon icon,
                               const QString& title,
                               const QString& subtitle,
                               const QString& actionText = QString(),
                               const std::function<void()>& onAction = nullptr,
                               const QColor& iconColor = QColor(0x8A, 0x94, 0xA6)) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("StateCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(32, 42, 32, 42);
    lay->setSpacing(10);
    lay->setAlignment(Qt::AlignCenter);

    auto* iconBadge = new QLabel(card);
    iconBadge->setFixedSize(56, 56);
    iconBadge->setAlignment(Qt::AlignCenter);
    iconBadge->setStyleSheet(QStringLiteral(
        "background-color: #161B25; border: 1px solid #333D4F; border-radius: 28px;"));
    iconBadge->setPixmap(renderVectorIconPixmap(icon, iconColor, 24));
    lay->addWidget(iconBadge, 0, Qt::AlignCenter);

    auto* titleLbl = new QLabel(title, card);
    titleLbl->setAlignment(Qt::AlignCenter);
    titleLbl->setWordWrap(true);
    titleLbl->setStyleSheet(QStringLiteral(
        "font-size: 17px; font-weight: 800; color: #F5F7FA; background: transparent; border: none;"));
    lay->addWidget(titleLbl);

    if (!subtitle.isEmpty()) {
        auto* subLbl = new QLabel(subtitle, card);
        subLbl->setObjectName(QStringLiteral("MutedLabel"));
        subLbl->setAlignment(Qt::AlignCenter);
        subLbl->setWordWrap(true);
        subLbl->setMaximumWidth(460);
        subLbl->setStyleSheet(QStringLiteral("font-size: 13px; color: #8A94A6; background: transparent; border: none;"));
        lay->addWidget(subLbl, 0, Qt::AlignCenter);
    }

    if (!actionText.isEmpty() && onAction) {
        lay->addSpacing(6);
        auto* btn = new QPushButton(actionText, card);
        btn->setObjectName(QStringLiteral("PrimaryBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        QObject::connect(btn, &QPushButton::clicked, card, onAction);
        lay->addWidget(btn, 0, Qt::AlignCenter);
    }
    return card;
}

inline int availableScrollWidth(const QScrollArea* scroll, int widgetWidth, int minWidth) {
    int hostW = widgetWidth - 62;
    if (scroll && scroll->viewport() && scroll->viewport()->width() > 100) {
        const int vpW = scroll->viewport()->width() - 14;
        hostW = (hostW <= 100) ? vpW : std::min(hostW, vpW);
    }
    return std::max(minWidth, hostW);
}

inline void repolishWidget(QWidget* w) {
    if (!w || !w->style()) return;
    w->style()->unpolish(w);
    w->style()->polish(w);
}

inline int screenFrameIntervalMs(const QWidget* w = nullptr) {
    const QScreen* scr = (w && w->screen()) ? w->screen() : QGuiApplication::primaryScreen();
    const double hz = (scr && scr->refreshRate() >= 30.0) ? scr->refreshRate() : 60.0;
    // Floor so 240 Hz -> 4 ms, 180 Hz -> 5 ms, 144 Hz -> 6 ms, 120 Hz -> 8 ms, 60 Hz -> 16 ms.
    return std::clamp(static_cast<int>(std::floor(1000.0 / hz)), 4, 16);
}

class SmoothScrollFilter : public QObject {
public:
    explicit SmoothScrollFilter(QScrollArea* scroll)
        : QObject(scroll), m_scroll(scroll), m_timer(new QTimer(this)) {
        m_timer->setTimerType(Qt::PreciseTimer);
        m_timer->setInterval(screenFrameIntervalMs(scroll));
        QObject::connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });

        if (auto* sb = m_scroll->verticalScrollBar()) {
            QObject::connect(sb, &QScrollBar::valueChanged, this, [this](int val) {
                if (!m_applying) {
                    m_timer->stop();
                    m_current = static_cast<double>(val);
                    m_target = m_current;
                }
            });
            QObject::connect(sb, &QScrollBar::rangeChanged, this, [this](int minV, int maxV) {
                const double lo = static_cast<double>(minV);
                const double hi = static_cast<double>(maxV);
                m_target = std::clamp(m_target, lo, hi);
                m_current = std::clamp(m_current, lo, hi);
            });
            sb->installEventFilter(this);
        }

        if (auto* vp = m_scroll->viewport()) {
            vp->installEventFilter(this);
        }
        m_scroll->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::Wheel || !m_scroll) {
            return QObject::eventFilter(watched, event);
        }
        auto* we = static_cast<QWheelEvent*>(event);
        const Qt::KeyboardModifiers mods = we->modifiers();
        if (mods.testFlag(Qt::ControlModifier) || mods.testFlag(Qt::ShiftModifier)) {
            return QObject::eventFilter(watched, event);
        }
        // Let native pixel-accurate touchpad gestures pass through untouched
        if (!we->pixelDelta().isNull() && we->phase() != Qt::NoScrollPhase) {
            m_timer->stop();
            if (auto* sb = m_scroll->verticalScrollBar()) {
                m_current = static_cast<double>(sb->value());
                m_target = m_current;
            }
            return false;
        }

        const QPoint angle = we->angleDelta();
        if (angle.y() == 0 || std::abs(angle.x()) > std::abs(angle.y())) {
            return QObject::eventFilter(watched, event);
        }

        auto* sb = m_scroll->verticalScrollBar();
        if (!sb || sb->maximum() <= sb->minimum()) {
            return false;
        }

        constexpr double kPixelsPerNotch = 120.0;
        const double sign = we->inverted() ? 1.0 : -1.0;
        const double deltaPx = sign * (static_cast<double>(angle.y()) / 120.0) * kPixelsPerNotch;

        if (!m_timer->isActive()) {
            m_current = static_cast<double>(sb->value());
            m_target = m_current;
            m_elapsed.start();
        }

        const double minV = static_cast<double>(sb->minimum());
        const double maxV = static_cast<double>(sb->maximum());
        m_target = std::clamp(m_target + deltaPx, minV, maxV);

        if (!m_timer->isActive() && std::abs(m_target - m_current) >= 0.5) {
            const int intervalMs = screenFrameIntervalMs(m_scroll);
            if (m_timer->interval() != intervalMs) {
                m_timer->setInterval(intervalMs);
            }
            m_timer->start();
            // Apply an immediate frame-0 micro-step matched to the screen refresh interval for zero latency.
            const double alpha0 = 1.0 - std::exp(-(intervalMs / 1000.0) * 16.0);
            m_current += (m_target - m_current) * alpha0;
            const int nextVal = std::clamp(static_cast<int>(std::lround(m_current)), sb->minimum(), sb->maximum());
            if (nextVal != sb->value()) {
                m_applying = true;
                sb->setValue(nextVal);
                m_applying = false;
            }
        }
        we->accept();
        return true;
    }

private:
    void tick() {
        auto* sb = m_scroll ? m_scroll->verticalScrollBar() : nullptr;
        if (!sb) {
            m_timer->stop();
            return;
        }

        const double dt = std::clamp(static_cast<double>(m_elapsed.restart()) / 1000.0, 0.001, 0.04);
        constexpr double kDecayRate = 16.0;
        const double alpha = 1.0 - std::exp(-dt * kDecayRate);
        m_current += (m_target - m_current) * alpha;

        if (std::abs(m_target - m_current) < 0.4) {
            m_current = m_target;
            m_timer->stop();
        }

        const int nextVal = std::clamp(static_cast<int>(std::lround(m_current)), sb->minimum(), sb->maximum());
        if (nextVal != sb->value()) {
            m_applying = true;
            sb->setValue(nextVal);
            m_applying = false;
        }
    }

    QPointer<QScrollArea> m_scroll;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_elapsed;
    double m_current = 0.0;
    double m_target = 0.0;
    bool m_applying = false;
};

inline void installSmoothScroll(QScrollArea* scroll) {
    if (!scroll) return;
    new SmoothScrollFilter(scroll);
}

#endif // QT_WIDGETS_LIB

} // namespace evw
