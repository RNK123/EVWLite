#pragma once

#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QString>
#include <algorithm>
#include <cmath>
#include <string_view>

namespace evw {

namespace detail {

inline bool isAsciiSpaceCh(char16_t ch) noexcept {
    return ch == u' ' || ch == u'\t' || ch == u'\n' || ch == u'\r' || ch == u'\f' || ch == u'\v';
}

inline bool isDateEdgeSep(QChar c) noexcept {
    const char16_t u = c.unicode();
    return c.isSpace() || u == u'\u00B7' || u == u'-' || u == u'\u2013' ||
           u == u'\u2014' || u == u'|' || u == u'\u2022' || u == u',';
}

inline bool isBulletSep(QChar c) noexcept {
    const char16_t u = c.unicode();
    return u == u'\u00B7' || u == u'\u2022' || u == u'|';
}

inline bool isAsciiDigit(QChar c) noexcept {
    const char16_t u = c.unicode();
    return u >= u'0' && u <= u'9';
}

inline char toAsciiLowerChar(char16_t u) noexcept {
    return (u >= u'A' && u <= u'Z') ? static_cast<char>(u + 32) : static_cast<char>(u);
}

inline bool matchAsciiInsensitive(QStringView sv, qsizetype pos, std::string_view lit) noexcept {
    if (pos + static_cast<qsizetype>(lit.size()) > sv.size()) return false;
    for (size_t i = 0; i < lit.size(); ++i) {
        const char16_t u = sv[pos + static_cast<qsizetype>(i)].unicode();
        if (u > 0x7F || toAsciiLowerChar(u) != lit[i]) return false;
    }
    return true;
}

inline bool isInlineTzBoundary(QStringView sv, qsizetype pos) noexcept {
    return pos >= sv.size() || isDateEdgeSep(sv[pos]);
}

// Matches a time expression ending at `end` (exclusive): H:MM or HH:MM or H:MM:SS or HH:MM:SS.
inline bool endsWithTimeExpr(QStringView sv, qsizetype end) noexcept {
    auto parseTwoDigits = [&](qsizetype idx) noexcept {
        return idx >= 0 && idx + 1 < end && isAsciiDigit(sv[idx]) && isAsciiDigit(sv[idx + 1]);
    };
    auto validLeftBoundary = [&](qsizetype start) noexcept {
        if (start <= 0) return true;
        const QChar c = sv[start - 1];
        return c.isSpace() || isDateEdgeSep(c) || c == QLatin1Char('(') || c == QLatin1Char('[');
    };
    // Try H:MM:SS / HH:MM:SS (min 7 chars)
    if (end >= 7 && sv[end - 3] == QLatin1Char(':') && sv[end - 6] == QLatin1Char(':') &&
        parseTwoDigits(end - 2) && parseTwoDigits(end - 5) && isAsciiDigit(sv[end - 7])) {
        const qsizetype start = (end >= 8 && isAsciiDigit(sv[end - 8])) ? (end - 8) : (end - 7);
        if (validLeftBoundary(start)) return true;
    }
    // Try H:MM / HH:MM (min 4 chars)
    if (end >= 4 && sv[end - 3] == QLatin1Char(':') && parseTwoDigits(end - 2) && isAsciiDigit(sv[end - 4])) {
        const qsizetype start = (end >= 5 && isAsciiDigit(sv[end - 5])) ? (end - 5) : (end - 4);
        if (validLeftBoundary(start)) return true;
    }
    return false;
}

inline void trimEdgeSepsAndTrailingTz(QString& s) {
    auto trimEdges = [&]() {
        qsizetype start = 0;
        qsizetype end = s.size();
        while (start < end && isDateEdgeSep(s[start])) ++start;
        while (end > start && isDateEdgeSep(s[end - 1])) --end;
        if (end < s.size()) s.truncate(end);
        if (start > 0) s.remove(0, start);
    };
    trimEdges();
    bool stripped = true;
    while (stripped && !s.isEmpty()) {
        stripped = false;
        const QStringView sv(s);
        qsizetype tzStart = -1;
        if (sv.size() >= 2 && (sv.back() == QLatin1Char('z') || sv.back() == QLatin1Char('Z'))) {
            tzStart = sv.size() - 1;
        } else if (sv.size() >= 4 &&
                   (matchAsciiInsensitive(sv, sv.size() - 3, "utc") ||
                    matchAsciiInsensitive(sv, sv.size() - 3, "gmt"))) {
            tzStart = sv.size() - 3;
        }
        if (tzStart > 0 && isDateEdgeSep(sv[tzStart - 1])) {
            qsizetype cut = tzStart;
            while (cut > 0 && isDateEdgeSep(sv[cut - 1])) --cut;
            s.truncate(cut);
            stripped = true;
        }
    }
    trimEdges();
}

inline QString toAsciiLowerString(QStringView sv) {
    bool isAscii = true;
    for (QChar c : sv) {
        if (c.unicode() > 0x7F) {
            isAscii = false;
            break;
        }
    }
    if (!isAscii) return sv.toString().toLower();
    QString out;
    out.resize(sv.size());
    for (qsizetype i = 0; i < sv.size(); ++i) {
        out[i] = QChar(static_cast<char16_t>(toAsciiLowerChar(sv[i].unicode())));
    }
    return out;
}

inline bool toAsciiLowerStack(QStringView sv, char* buf, size_t bufSize, std::string_view& out) noexcept {
    if (static_cast<size_t>(sv.size()) > bufSize) return false;
    for (qsizetype i = 0; i < sv.size(); ++i) {
        const char16_t u = sv[i].unicode();
        if (u > 0x7F) return false;
        buf[i] = toAsciiLowerChar(u);
    }
    out = std::string_view(buf, static_cast<size_t>(sv.size()));
    return true;
}

inline bool containsAsciiInsensitive(QStringView sv, std::string_view needle) noexcept {
    const qsizetype nLen = static_cast<qsizetype>(needle.size());
    if (nLen <= 0 || sv.size() < nLen) return false;
    const qsizetype limit = sv.size() - nLen;
    for (qsizetype i = 0; i <= limit; ++i) {
        if (matchAsciiInsensitive(sv, i, needle)) return true;
    }
    return false;
}

inline QString simplifyWhitespace(QStringView sv) {
    qsizetype start = 0;
    qsizetype end = sv.size();
    while (start < end && sv[start].isSpace()) ++start;
    while (end > start && sv[end - 1].isSpace()) --end;
    if (start >= end) return {};
    QString out;
    out.reserve(end - start);
    bool inSpace = false;
    for (qsizetype i = start; i < end; ++i) {
        const QChar c = sv[i];
        if (c.isSpace()) {
            inSpace = true;
        } else {
            if (inSpace) {
                out.append(QLatin1Char(' '));
                inSpace = false;
            }
            out.append(c);
        }
    }
    return out;
}

} // namespace detail

// ── Pure formatting helpers (testable without QtWidgets / QApplication) ──

inline QString cleanDateSubtitle(const QString& raw) {
    QString s = detail::simplifyWhitespace(raw);
    if (s.isEmpty()) return {};

    // Single pass: strip inline Z / UTC / GMT immediately following a time expression.
    const qsizetype n = s.size();
    const QStringView sv(s);
    QString out;
    out.reserve(n);
    for (qsizetype i = 0; i < n; ) {
        const QChar c = sv[i];
        if (c == QLatin1Char(' ') && i + 4 <= n &&
            (detail::matchAsciiInsensitive(sv, i + 1, "utc") ||
             detail::matchAsciiInsensitive(sv, i + 1, "gmt")) &&
            detail::isInlineTzBoundary(sv, i + 4) &&
            detail::endsWithTimeExpr(sv, i)) {
            i += 4;
            continue;
        }
        if ((c == QLatin1Char('z') || c == QLatin1Char('Z')) &&
            detail::isInlineTzBoundary(sv, i + 1)) {
            qsizetype timeEnd = i;
            if (timeEnd > 0 && sv[timeEnd - 1] == QLatin1Char(' ')) --timeEnd;
            if (detail::endsWithTimeExpr(sv, timeEnd)) {
                if (timeEnd < i && !out.isEmpty() && out.back() == QLatin1Char(' ')) {
                    out.chop(1);
                }
                ++i;
                continue;
            }
        }
        out.append(c);
        ++i;
    }

    detail::trimEdgeSepsAndTrailingTz(out);

    // Collapse duplicate bullet separators (·, •, |) with optional surrounding spaces to " · ".
    bool hasDup = false;
    {
        int sepsInRun = 0;
        for (qsizetype i = 0; i < out.size(); ++i) {
            const QChar c = out[i];
            if (detail::isBulletSep(c)) {
                if (++sepsInRun >= 2) {
                    hasDup = true;
                    break;
                }
            } else if (!c.isSpace()) {
                sepsInRun = 0;
            }
        }
    }
    if (hasDup) {
        QString collapsed;
        collapsed.reserve(out.size());
        const QStringView ov(out);
        for (qsizetype i = 0; i < ov.size(); ) {
            qsizetype j = i;
            while (j < ov.size() && ov[j].isSpace()) ++j;
            if (j < ov.size() && detail::isBulletSep(ov[j])) {
                int count = 0;
                qsizetype k = j;
                while (k < ov.size()) {
                    if (detail::isBulletSep(ov[k])) {
                        ++count;
                        ++k;
                    } else if (ov[k].isSpace()) {
                        ++k;
                    } else {
                        break;
                    }
                }
                if (count >= 2) {
                    collapsed.append(u" \u00B7 ");
                    i = k;
                    continue;
                }
            }
            collapsed.append(ov[i]);
            ++i;
        }
        out = std::move(collapsed);
        detail::trimEdgeSepsAndTrailingTz(out);
    }

    return detail::simplifyWhitespace(out);
}

inline QString normalizeAthleteName(const QString& name) {
    bool isAscii = true;
    for (const QChar c : name) {
        if (c.unicode() > 0x7F) {
            isAscii = false;
            break;
        }
    }
    const QString src = isAscii ? name : name.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(src.size());
    bool pendingSpace = false;
    for (const QChar c : src) {
        const char16_t u = c.unicode();
        if (u <= 0x7F) {
            if ((u >= u'a' && u <= u'z') || (u >= u'0' && u <= u'9')) {
                if (pendingSpace && !out.isEmpty()) {
                    out.append(QLatin1Char(' '));
                    pendingSpace = false;
                }
                out.append(c);
            } else if (u >= u'A' && u <= u'Z') {
                if (pendingSpace && !out.isEmpty()) {
                    out.append(QLatin1Char(' '));
                    pendingSpace = false;
                }
                out.append(QChar(static_cast<char16_t>(u + 32)));
            } else if (detail::isAsciiSpaceCh(u)) {
                if (!out.isEmpty()) pendingSpace = true;
            }
        } else if (c.isLetterOrNumber()) {
            if (pendingSpace && !out.isEmpty()) {
                out.append(QLatin1Char(' '));
                pendingSpace = false;
            }
            out.append(c.toLower());
        } else if (c.isSpace()) {
            if (!out.isEmpty()) pendingSpace = true;
        }
    }
    return out;
}

inline QString athleteInitials(const QString& name) {
    const QStringView sv(name);
    const qsizetype n = sv.size();
    if (n == 0) return QStringLiteral("?");

    auto isOpenQuote = [](QChar c) noexcept {
        const char16_t u = c.unicode();
        return u == u'"' || u == 0x00AB || u == 0x201C;
    };
    auto isCloseQuote = [](QChar c) noexcept {
        const char16_t u = c.unicode();
        return u == u'"' || u == 0x00BB || u == 0x201D;
    };

    int allCount = 0;
    QChar allFirst1, allFirst2, allLast1;
    bool hasAllFirst2 = false;

    int unqCount = 0;
    QChar unqFirst1, unqLast1;

    bool inQuote = false;
    qsizetype i = 0;
    while (i < n) {
        while (i < n && sv[i].isSpace()) ++i;
        if (i >= n) break;
        const qsizetype start = i;
        while (i < n && !sv[i].isSpace()) ++i;
        const qsizetype end = i;

        const bool startsQ = isOpenQuote(sv[start]);
        const bool endsQ = isCloseQuote(sv[end - 1]);
        const bool quoted = inQuote || startsQ;
        if (startsQ && !endsQ) inQuote = true;
        else if (inQuote && endsQ) inQuote = false;
        else if (startsQ && endsQ) inQuote = false;

        QChar tok1, tok2;
        bool has1 = false;
        bool has2 = false;
        for (qsizetype k = start; k < end; ++k) {
            const QChar c = sv[k];
            if (c.isLetterOrNumber()) {
                if (!has1) {
                    tok1 = c;
                    has1 = true;
                } else {
                    tok2 = c;
                    has2 = true;
                    break;
                }
            }
        }
        if (!has1) continue;

        if (allCount == 0) {
            allFirst1 = tok1;
            allFirst2 = tok2;
            hasAllFirst2 = has2;
        }
        allLast1 = tok1;
        ++allCount;

        if (!quoted) {
            if (unqCount == 0) unqFirst1 = tok1;
            unqLast1 = tok1;
            ++unqCount;
        }
    }

    if (unqCount >= 2) {
        QString out;
        out.resize(2);
        out[0] = unqFirst1.toUpper();
        out[1] = unqLast1.toUpper();
        return out;
    }
    if (allCount == 0) return QStringLiteral("?");
    if (allCount == 1) {
        if (!hasAllFirst2) {
            return QString(allFirst1.toUpper());
        }
        QString out;
        out.resize(2);
        out[0] = allFirst1.toUpper();
        out[1] = allFirst2.toUpper();
        return out;
    }
    QString out;
    out.resize(2);
    out[0] = allFirst1.toUpper();
    out[1] = allLast1.toUpper();
    return out;
}

inline QString formatDivisionWithWeight(const QString& division,
                                        const QHash<QString, QString>& divisionWeights = {}) {
    QString trimmed = detail::simplifyWhitespace(division);
    if (trimmed.isEmpty()) return {};
    const QString low = detail::toAsciiLowerString(trimmed);
    if (low.contains(QLatin1StringView("kg")) || low.contains(QLatin1StringView("lb"))) {
        return trimmed;
    }

    auto formatPair = [](const QString& a, auto b) {
        QString out;
        out.reserve(a.size() + 3 + b.size());
        out.append(a);
        out.append(u" \u00B7 ");
        out.append(b);
        return out;
    };

    if (!divisionWeights.isEmpty()) {
        // Exact match first, then longest matching key (tie-break lexicographically) for deterministic results
        if (const auto exact = divisionWeights.constFind(low);
            exact != divisionWeights.constEnd()) {
            const QStringView ev = QStringView(exact.value()).trimmed();
            if (!ev.isEmpty()) return formatPair(trimmed, ev);
        }
        QString bestKey;
        QString bestVal;
        for (auto it = divisionWeights.cbegin(); it != divisionWeights.cend(); ++it) {
            const QString k = detail::toAsciiLowerString(QStringView(it.key()).trimmed());
            const QString v = it.value().trimmed();
            if (k.isEmpty() || v.isEmpty()) continue;
            if (low == k) {
                return formatPair(trimmed, v);
            }
            if (low.contains(k) || k.contains(low)) {
                if (k.size() > bestKey.size() || (k.size() == bestKey.size() && k < bestKey)) {
                    bestKey = k;
                    bestVal = v;
                }
            }
        }
        if (!bestVal.isEmpty()) {
            return formatPair(trimmed, bestVal);
        }
    }

    const bool isWomen = low.contains(QLatin1StringView("women")) || low.contains(QLatin1StringView("femme"));
    QLatin1StringView weight;
    if (low.contains(QLatin1StringView("open weight")) || low == QLatin1StringView("open")) return trimmed;
    if (low == QLatin1StringView("cw") || low.contains(QLatin1StringView("catchweight"))) return trimmed;
    if (low.contains(QLatin1StringView("super heavyweight"))) weight = isWomen ? QLatin1StringView("80+ kg") : QLatin1StringView("115+ kg");
    else if (low.contains(QLatin1StringView("light heavyweight"))) weight = isWomen ? QLatin1StringView("80 kg") : QLatin1StringView("105 kg");
    else if (low.contains(QLatin1StringView("heavyweight"))) weight = isWomen ? QLatin1StringView("80+ kg") : QLatin1StringView("115 kg");
    else if (low.contains(QLatin1StringView("middleweight"))) weight = isWomen ? QLatin1StringView("70 kg") : QLatin1StringView("95 kg");
    else if (low.contains(QLatin1StringView("welterweight"))) weight = isWomen ? QLatin1StringView("65 kg") : QLatin1StringView("85 kg");
    else if (low.contains(QLatin1StringView("lightweight"))) weight = isWomen ? QLatin1StringView("60 kg") : QLatin1StringView("77 kg");
    else if (low.contains(QLatin1StringView("featherweight"))) weight = isWomen ? QLatin1StringView("55 kg") : QLatin1StringView("70 kg");
    return weight.isEmpty() ? trimmed : formatPair(trimmed, weight);
}

inline QString localizePortalActionLabel(const QString& rawLabel, const QString& kind) {
    if (kind == QLatin1StringView("buy")) {
        return QStringLiteral("Acheter le PPV");
    }
    if (kind == QLatin1StringView("signin")) {
        return QStringLiteral("Se connecter");
    }

    const QString trimmed = detail::simplifyWhitespace(rawLabel);
    if (trimmed.isEmpty()) {
        return (kind == QLatin1StringView("watch")) ? QStringLiteral("Regarder") : QString();
    }

    auto matchLabel = [](const auto& low) -> QString {
        if (low == "buy ticket" || low == "buy tickets" || low == "buy ppv" ||
            low == "buy now" || low == "purchase") return QStringLiteral("Acheter le PPV");
        if (low == "sign in" || low == "log in" || low == "login") return QStringLiteral("Se connecter");
        if (low == "watch now" || low == "watch" || low == "watch live" ||
            low == "play" || low == "enter stream") return QStringLiteral("Regarder");
        if (low == "resume" || low == "continue" || low == "continue watching") return QStringLiteral("Reprendre");
        if (low == "rewatch" || low == "watch replay") return QStringLiteral("Regarder le replay");
        if (low == "sign up" || low == "register" || low == "create account") return QStringLiteral("Cr\u00E9er un compte");
        if (low == "subscribe") return QStringLiteral("S'abonner");
        if (low == "share") return QStringLiteral("Partager");
        if (low == "read more") return QStringLiteral("Lire plus");
        if (low == "read less") return QStringLiteral("Lire moins");
        return {};
    };

    char buf[64];
    std::string_view low;
    if (detail::toAsciiLowerStack(trimmed, buf, sizeof(buf), low)) {
        const QString mapped = matchLabel(low);
        if (!mapped.isEmpty()) return mapped;
    } else {
        const QString mapped = matchLabel(trimmed.toLower().toUtf8());
        if (!mapped.isEmpty()) return mapped;
    }
    return trimmed;
}

inline QString formatCountdown(qint64 targetUtcMs, qint64 nowUtcMs = 0) {
    if (targetUtcMs <= 0) return {};
    const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();
    const qint64 diffMs = targetUtcMs - now;
    if (diffMs <= 0) return QStringLiteral("EN DIRECT");
    const qint64 totalSec = diffMs / 1000;
    if (totalSec < 60) return QStringLiteral("Bient\u00F4t");
    const qint64 days = totalSec / 86400;
    const qint64 hours = (totalSec % 86400) / 3600;
    const qint64 mins = (totalSec % 3600) / 60;
    const qint64 secs = totalSec % 60;
    if (days >= 1) {
        return QStringLiteral("%1j %2h %3m").arg(days).arg(hours, 2, 10, QLatin1Char('0')).arg(mins, 2, 10, QLatin1Char('0'));
    }
    if (hours >= 1) {
        return QStringLiteral("%1h %2m %3s").arg(hours).arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1m %2s").arg(mins).arg(secs, 2, 10, QLatin1Char('0'));
}

inline QString formatEventLocalDateTime(qint64 utcMs) {
    if (utcMs <= 0) return {};
    const QDateTime dt = QDateTime::fromMSecsSinceEpoch(utcMs).toLocalTime();
    if (!dt.isValid()) return {};
    return QLocale().toString(dt, QStringLiteral("dd MMM yyyy \u00B7 HH:mm"));
}

inline QString formatDurationHms(double secs) {
    const qint64 total = std::isfinite(secs) ? std::max<qint64>(0, static_cast<qint64>(std::floor(secs))) : 0;
    const qint64 h = total / 3600;
    const qint64 m = (total % 3600) / 60;
    const qint64 s = total % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

} // namespace evw
