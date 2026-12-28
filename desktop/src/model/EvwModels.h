#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <cmath>
#include <utility>

namespace evw {

struct EventSummary {
    int id = 0;
    QString slug;
    QString title;
    int sortOrder = 0;
    QString location;
    QString bannerUrl;
    QString ppvUrl;
    QString ticketsUrl;
    QString link;
    qint64 startTimeUtcMs = 0;
    bool isUpcoming = false;
    QString modifiedIso;
};

struct HomeHeroEvent {
    QString title;
    QString slug;
    QString location;
    QString bannerUrl;
    QString ppvUrl;
    QString ticketsUrl;
    QString detailsUrl;
    QString aviaSectionClass;
    QString aviaCssUrl;
    qint64 startTimeUtcMs = 0;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int tzOffsetMin = 0;
    bool isEvw = true;
    int eventNum = 0;
    bool valid() const { return !title.isEmpty(); }
};

struct Matchup {
    QString title;
    QString imageUrl;
    QString section;
    QString caption;
    QString arm;         // "Right" | "Left" | ""
    QString weightClass; // e.g. "Super Heavyweight (115kg+)"
    QString stakes;      // e.g. "World Title" | "Supermatch" | ""
    int boutNumber = 0;
    QString athleteA;
    QString athleteB;
};

struct EventDetail {
    int id = 0;
    QString slug;
    QString title;
    QString dateLine;
    QStringList timings;
    QVector<Matchup> matchups;
};

struct RankedAthlete {
    int rank = 0;
    QString name;
    QString country;
    QString photoUrl;
    QString movement;
};

struct RankingDivision {
    QString title;
    QString weightSubtitle;
    QString arm; // "Right" | "Left" | "Other"
    RankedAthlete champion;
    QVector<RankedAthlete> athletes;
};

struct MatchResult {
    QString winner;
    QString score;
    QString loser;
    QString division;
};

struct ResultEvent {
    QString title;
    QString dateLocation;
    QVector<MatchResult> matches;
};

struct PortalTile {
    int sectionIdx = 0;
    int tileIdx = 0;
    QString title;
    QString subtitle;
    QString duration;
    QString thumbnailUrl;
    double progress = 0.0;
};

struct PortalSection {
    QString title;
    QVector<PortalTile> tiles;
};

struct PortalCatalog {
    bool loggedIn = false;
    bool authKnown = false;
    bool hasSignInModal = false;
    bool loading = true;
    QVector<PortalSection> sections;
};

struct PortalDialogAction {
    int index = 0;
    QString label;
    QString kind = QStringLiteral("other");
};

struct PortalDialogState {
    bool open = false;
    QString title;
    QString description;
    QString imageUrl;
    QVector<PortalDialogAction> actions;
};

struct PlayerState {
    bool hasVideo = false;
    bool paused = true;
    bool buffering = false;
    double currentTime = 0.0;
    double duration = 0.0;
    bool isLive = false;
    bool muted = false;
    double volume = 1.0;
    double playbackRate = 1.0;
    int videoHeight = 0;
    QString errorMessage;
};

// Fight card tiers as published on evwsports.com event pages.
enum class MatchTier : int { Main = 0, Extended = 1, Prelim = 2, Other = 3 };

inline MatchTier matchTierFromText(const QString& text) {
    const QString low = text.toLower();
    if (low.contains(QLatin1String("extended"))) return MatchTier::Extended;
    if (low.contains(QLatin1String("main card")) || low.contains(QLatin1String("main event"))) {
        return MatchTier::Main;
    }
    if (low.contains(QLatin1String("prelim")) || low.contains(QLatin1String("undercard")) ||
        low.contains(QLatin1String("youtube")) || low.contains(QLatin1String("free"))) return MatchTier::Prelim;
    auto hasWholeWord = [&](QLatin1StringView word) {
        qsizetype pos = low.indexOf(word);
        while (pos >= 0) {
            const bool leftOk = (pos == 0) || !low[pos - 1].isLetterOrNumber();
            const qsizetype end = pos + word.size();
            const bool rightOk = (end >= low.size()) || !low[end].isLetterOrNumber();
            if (leftOk && rightOk) return true;
            pos = low.indexOf(word, pos + 1);
        }
        return false;
    };
    if (hasWholeWord(QLatin1StringView("main"))) return MatchTier::Main;
    return MatchTier::Other;
}

inline QString matchTierLabel(MatchTier t) {
    switch (t) {
    case MatchTier::Main: return QStringLiteral("Carte principale");
    case MatchTier::Extended: return QStringLiteral("Extended Pass");
    case MatchTier::Prelim: return QStringLiteral("Préliminaires");
    default: return QStringLiteral("Autres combats");
    }
}

inline QString matchTierAccess(MatchTier t) {
    switch (t) {
    case MatchTier::Main: return QStringLiteral("Inclus dans le PPV Main Card");
    case MatchTier::Extended: return QStringLiteral("Inclus dans l'Extended Pass");
    case MatchTier::Prelim: return QStringLiteral("Gratuit sur la chaîne YouTube");
    default: return QString();
    }
}

inline QString matchTierShortBadge(MatchTier t) {
    switch (t) {
    case MatchTier::Main: return QStringLiteral("MAIN CARD");
    case MatchTier::Extended: return QStringLiteral("EXTENDED");
    case MatchTier::Prelim: return QStringLiteral("GRATUIT");
    default: return QString();
    }
}

inline QString formatMatchResultKey(const ResultEvent& ev, const MatchResult& m) {
    static constexpr QLatin1Char kSep('\x1f');
    return ev.title + kSep + m.division + kSep + m.winner + kSep + m.loser + kSep + m.score;
}

// Alphabetical order so hidden anti-spoiler cards never leak the winner by position.
inline std::pair<QString, QString> spoilerSafeMatchOrder(const MatchResult& m) {
    const bool winnerFirst = m.winner.compare(m.loser, Qt::CaseInsensitive) <= 0;
    return winnerFirst ? std::make_pair(m.winner, m.loser) : std::make_pair(m.loser, m.winner);
}

inline QString formatPlaybackTime(double seconds) {
    if (seconds < 0.0 || !std::isfinite(seconds)) return QStringLiteral("0:00");
    static constexpr double kMaxSeconds = 3600.0 * 999999.0;
    const double clamped = seconds > kMaxSeconds ? kMaxSeconds : seconds;
    const qint64 total = static_cast<qint64>(clamped);
    const qint64 h = total / 3600;
    const qint64 m = (total % 3600) / 60;
    const qint64 s = total % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(h)
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

} // namespace evw
