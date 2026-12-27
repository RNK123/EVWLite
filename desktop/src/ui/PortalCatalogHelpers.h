#pragma once

#include "model/EvwModels.h"
#include <QFont>
#include <QFontMetrics>
#include <QSize>
#include <QString>
#include <QTextLayout>
#include <QTextOption>

namespace evw {

inline bool isUpcomingSection(const QString& sectionTitle) {
    const QString s = sectionTitle.toLower();
    return s.contains(QLatin1String("upcoming")) || s.contains(QLatin1String("venir")) ||
           s.contains(QLatin1String("schedule")) || s.contains(QLatin1String("soon"));
}

inline QString localizeSectionTitle(const QString& raw) {
    const QString low = raw.trimmed().toLower();
    if (low.contains(QLatin1String("upcoming"))) return QStringLiteral("À venir");
    if (low.contains(QLatin1String("live"))) return QStringLiteral("En direct");
    if (low.contains(QLatin1String("continue"))) return QStringLiteral("Reprendre");
    if (low.contains(QLatin1String("replay")) || low.contains(QLatin1String("past"))) return QStringLiteral("Replays");
    if (low.contains(QLatin1String("pay per view")) || low == QLatin1String("ppv")) return QStringLiteral("PPV");
    return raw;
}

inline QSize quantizePixmapSize(const QSize& sz) {
    if (sz.isEmpty()) return sz;
    auto q = [](int v) { return ((v + 15) / 16) * 16; };
    return QSize(q(sz.width()), q(sz.height()));
}

enum class TileKind { Live, Upcoming, Replay };

// Prioritizes LIVE > UPCOMING > REPLAY, checking explicit LIVE keywords BEFORE duration non-empty.
inline TileKind classifyPortalTile(const PortalTile& tile, const QString& sectionTitle) {
    const QString hay = (tile.title + QLatin1Char(' ') + tile.subtitle + QLatin1Char(' ') + sectionTitle).toLower();
    if (hay.contains(QLatin1String("en direct")) ||
        hay.contains(QLatin1String("live now")) ||
        hay.contains(QLatin1String("watch live")) ||
        hay.contains(QLatin1String("on air"))) {
        return TileKind::Live;
    }
    if (isUpcomingSection(sectionTitle) && tile.duration.isEmpty()) {
        return TileKind::Upcoming;
    }
    if (tile.duration.isEmpty()) {
        return TileKind::Live;
    }
    return TileKind::Replay;
}

inline int tilePriorityRank(TileKind k) {
    if (k == TileKind::Live) return 0;
    if (k == TileKind::Upcoming) return 1;
    return 2;
}

inline QString elideTwoLines(const QFont& font, const QString& text, int maxWidth) {
    if (text.isEmpty() || maxWidth <= 20) return text;
    QTextLayout layout(text, font);
    QTextOption opt;
    opt.setWrapMode(QTextOption::WordWrap);
    layout.setTextOption(opt);
    layout.beginLayout();
    QString out;
    for (int lineIdx = 0; lineIdx < 2; ++lineIdx) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) break;
        line.setLineWidth(maxWidth);
        if (lineIdx == 1) {
            const QString rest = text.mid(line.textStart());
            const QFontMetrics fm(font);
            out += fm.elidedText(rest, Qt::ElideRight, maxWidth);
        } else {
            out += text.mid(line.textStart(), line.textLength()).trimmed();
            if (line.textStart() + line.textLength() < text.size()) {
                out += QLatin1Char('\n');
            }
        }
    }
    layout.endLayout();
    return out;
}

} // namespace evw
