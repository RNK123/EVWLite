#include "data/EvwParsers.h"
#include "ui/UiUtils.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace evw {

namespace {

inline bool isAsciiDigitCh(char16_t u) noexcept {
    return u >= u'0' && u <= u'9';
}

inline char16_t toAsciiLowerCh(char16_t u) noexcept {
    return (u >= u'A' && u <= u'Z') ? static_cast<char16_t>(u + 32) : u;
}

inline bool startsWithAsciiCI(QStringView sv, QLatin1StringView lit) noexcept {
    if (sv.size() < lit.size()) return false;
    for (qsizetype i = 0; i < lit.size(); ++i) {
        if (toAsciiLowerCh(sv[i].unicode()) != static_cast<char16_t>(lit[i].toLatin1())) return false;
    }
    return true;
}

// Parses ^(evw|kot)(\d+)(?:-matches)?$ case-insensitively with zero allocations.
bool parseEventSlug(QStringView slug, bool& isEvw, int& num) noexcept {
    if (slug.size() < 4) return false;
    if (startsWithAsciiCI(slug, QLatin1StringView("evw"))) {
        isEvw = true;
    } else if (startsWithAsciiCI(slug, QLatin1StringView("kot"))) {
        isEvw = false;
    } else {
        return false;
    }
    qsizetype i = 3;
    int val = 0;
    const qsizetype digitStart = i;
    while (i < slug.size() && isAsciiDigitCh(slug[i].unicode())) {
        val = val * 10 + (slug[i].unicode() - u'0');
        ++i;
    }
    if (i == digitStart) return false;
    if (i < slug.size()) {
        const QStringView rest = slug.sliced(i);
        if (rest.size() != 8 || !startsWithAsciiCI(rest, QLatin1StringView("-matches"))) {
            return false;
        }
    }
    num = val;
    return true;
}

// Strips ^(?:evw|kott)\d*-?athletes?- case-insensitively; returns true if matched.
bool stripAthletePrefix(QStringView& sv) noexcept {
    qsizetype i = 0;
    if (startsWithAsciiCI(sv, QLatin1StringView("evw"))) {
        i = 3;
    } else if (startsWithAsciiCI(sv, QLatin1StringView("kott"))) {
        i = 4;
    } else {
        return false;
    }
    while (i < sv.size() && isAsciiDigitCh(sv[i].unicode())) ++i;
    if (i < sv.size() && sv[i] == QLatin1Char('-')) ++i;
    const QStringView rest = sv.sliced(i);
    if (startsWithAsciiCI(rest, QLatin1StringView("athletes-"))) {
        sv = rest.sliced(9);
        return true;
    }
    if (startsWithAsciiCI(rest, QLatin1StringView("athlete-"))) {
        sv = rest.sliced(8);
        return true;
    }
    return false;
}

// Strips (?:-\d+x\d+|[-_]\d+)$ from the end of sv.
void stripAthleteSuffix(QStringView& sv) noexcept {
    const qsizetype n = sv.size();
    if (n < 2) return;
    qsizetype i = n;
    while (i > 0 && isAsciiDigitCh(sv[i - 1].unicode())) --i;
    if (i == n || i == 0) return;
    const char16_t sep = sv[i - 1].unicode();
    if (sep == u'-' || sep == u'_') {
        sv = sv.left(i - 1);
        return;
    }
    if (sep == u'x' || sep == u'X') {
        qsizetype j = i - 1;
        while (j > 0 && isAsciiDigitCh(sv[j - 1].unicode())) --j;
        if (j < i - 1 && j > 0 && sv[j - 1] == QLatin1Char('-')) {
            sv = sv.left(j - 1);
        }
    }
}

bool appendDecodedEntity(QStringView text, qsizetype amp, qsizetype& nextPos, QString& out) noexcept {
    const qsizetype semi = text.indexOf(QLatin1Char(';'), amp + 1);
    if (semi <= amp + 1 || semi - amp > 10) return false;
    const QStringView ent = text.sliced(amp + 1, semi - amp - 1);
    if (ent.startsWith(QLatin1Char('#'))) {
        bool ok = false;
        uint code = 0;
        if (ent.size() >= 2 && (ent[1] == QLatin1Char('x') || ent[1] == QLatin1Char('X'))) {
            code = ent.sliced(2).toUInt(&ok, 16);
        } else {
            code = ent.sliced(1).toUInt(&ok, 10);
        }
        if (ok && code > 0 && code <= 0x10FFFF) {
            if (code <= 0xFFFF) {
                out += QChar(static_cast<char16_t>(code));
            } else {
                out += QChar::fromUcs4(code);
            }
            nextPos = semi + 1;
            return true;
        }
        return false;
    }
    static constexpr struct {
        QLatin1StringView name;
        char16_t ch;
    } kNamed[] = {
        {QLatin1StringView("amp"),    u'&'},
        {QLatin1StringView("lt"),     u'<'},
        {QLatin1StringView("gt"),     u'>'},
        {QLatin1StringView("quot"),   u'"'},
        {QLatin1StringView("apos"),   u'\''},
        {QLatin1StringView("nbsp"),   u' '},
        {QLatin1StringView("ndash"),  u'\u2013'},
        {QLatin1StringView("mdash"),  u'\u2014'},
        {QLatin1StringView("rsquo"),  u'\u2019'},
        {QLatin1StringView("lsquo"),  u'\u2018'},
        {QLatin1StringView("rdquo"),  u'\u201D'},
        {QLatin1StringView("ldquo"),  u'\u201C'},
        {QLatin1StringView("hellip"), u'\u2026'},
    };
    for (const auto& item : kNamed) {
        if (ent == item.name) {
            out += QChar(item.ch);
            nextPos = semi + 1;
            return true;
        }
    }
    return false;
}

bool isHiddenAllDevices(QStringView tag) {
    return tag.contains(QLatin1String("av-desktop-hide"), Qt::CaseInsensitive) &&
           tag.contains(QLatin1String("av-medium-hide"), Qt::CaseInsensitive) &&
           tag.contains(QLatin1String("av-small-hide"), Qt::CaseInsensitive) &&
           tag.contains(QLatin1String("av-mini-hide"), Qt::CaseInsensitive);
}

QString stripHiddenAviaSections(const QString& html) {
    static const QRegularExpression secRe(
        QStringLiteral("<div\\b[^>]*class=[\"'][^\"']*avia-section[^\"']*[\"'][^>]*>"),
        QRegularExpression::CaseInsensitiveOption);

    QVector<QPair<qsizetype, bool>> sections;
    auto it = secRe.globalMatchView(QStringView(html));
    while (it.hasNext()) {
        const auto m = it.next();
        sections.append({m.capturedStart(), isHiddenAllDevices(m.capturedView(0))});
    }
    if (sections.isEmpty()) return html;

    bool anyHidden = false;
    for (const auto& s : sections) {
        if (s.second) {
            anyHidden = true;
            break;
        }
    }
    if (!anyHidden) return html;

    QString out;
    out.reserve(html.size());
    out += QStringView(html).left(sections.first().first);
    for (qsizetype i = 0; i < sections.size(); ++i) {
        if (sections[i].second) continue;
        const qsizetype start = sections[i].first;
        const qsizetype end = (i + 1 < sections.size()) ? sections[i + 1].first : html.size();
        out += QStringView(html).sliced(start, end - start);
    }
    return out;
}
} // namespace

QString decodeHtmlEntities(QString text) {
    qsizetype amp = text.indexOf(QLatin1Char('&'));
    if (amp < 0) {
        return text;
    }

    const qsizetype n = text.size();
    QString out;
    out.reserve(n);
    qsizetype pos = 0;

    while (amp >= 0) {
        out += QStringView(text).sliced(pos, amp - pos);
        const qsizetype semi = text.indexOf(QLatin1Char(';'), amp + 1);
        if (semi > amp + 1 && semi - amp <= 10) {
            const QStringView ent = QStringView(text).sliced(amp + 1, semi - amp - 1);
            bool replaced = false;
            if (ent.startsWith(QLatin1Char('#'))) {
                bool ok = false;
                uint code = 0;
                if (ent.size() >= 2 && (ent[1] == QLatin1Char('x') || ent[1] == QLatin1Char('X'))) {
                    code = ent.sliced(2).toUInt(&ok, 16);
                } else {
                    code = ent.sliced(1).toUInt(&ok, 10);
                }
                if (ok && code > 0 && code <= 0x10FFFF) {
                    if (code <= 0xFFFF) {
                        out += QChar(static_cast<char16_t>(code));
                    } else {
                        out += QChar::fromUcs4(code);
                    }
                    replaced = true;
                }
            } else {
                static const struct {
                    QLatin1StringView name;
                    char16_t ch;
                } kNamed[] = {
                    {QLatin1StringView("amp"),    u'&'},
                    {QLatin1StringView("lt"),     u'<'},
                    {QLatin1StringView("gt"),     u'>'},
                    {QLatin1StringView("quot"),   u'"'},
                    {QLatin1StringView("apos"),   u'\''},
                    {QLatin1StringView("nbsp"),   u' '},
                    {QLatin1StringView("ndash"),  u'\u2013'},
                    {QLatin1StringView("mdash"),  u'\u2014'},
                    {QLatin1StringView("rsquo"),  u'\u2019'},
                    {QLatin1StringView("lsquo"),  u'\u2018'},
                    {QLatin1StringView("rdquo"),  u'\u201D'},
                    {QLatin1StringView("ldquo"),  u'\u201C'},
                    {QLatin1StringView("hellip"), u'\u2026'},
                };
                for (const auto& item : kNamed) {
                    if (ent == item.name) {
                        out += QChar(item.ch);
                        replaced = true;
                        break;
                    }
                }
            }
            if (replaced) {
                pos = semi + 1;
                amp = text.indexOf(QLatin1Char('&'), pos);
                continue;
            }
        }
        out += QLatin1Char('&');
        pos = amp + 1;
        amp = text.indexOf(QLatin1Char('&'), pos);
    }

    out += QStringView(text).sliced(pos);
    return out;
}

QString stripHtmlTags(const QString& html) {
    const qsizetype n = html.size();
    if (n == 0) return {};

    QString out;
    out.reserve(n);
    const QStringView hv(html);
    bool pendingSpace = false;

    auto emitChar = [&](QChar c) {
        if (c.isSpace()) {
            if (!out.isEmpty()) pendingSpace = true;
        } else {
            if (pendingSpace) {
                out.append(QLatin1Char(' '));
                pendingSpace = false;
            }
            out.append(c);
        }
    };

    QString entityTmp;
    qsizetype i = 0;
    while (i < n) {
        const QChar c = hv[i];
        if (c == QLatin1Char('<')) {
            const qsizetype gt = hv.indexOf(QLatin1Char('>'), i + 1);
            if (gt >= 0) {
                if (gt > i + 1) {
                    if (!out.isEmpty()) pendingSpace = true;
                    i = gt + 1;
                    continue;
                }
            } else if (i + 1 < n) {
                const QChar next = hv[i + 1];
                if ((next >= QLatin1Char('a') && next <= QLatin1Char('z')) ||
                    (next >= QLatin1Char('A') && next <= QLatin1Char('Z')) ||
                    next == QLatin1Char('/')) {
                    break;
                }
            }
        } else if (c == QLatin1Char('&')) {
            entityTmp.clear();
            qsizetype nextPos = i;
            if (appendDecodedEntity(hv, i, nextPos, entityTmp)) {
                for (const QChar ec : entityTmp) emitChar(ec);
                i = nextPos;
                continue;
            }
        }
        emitChar(c);
        ++i;
    }
    return out;
}

QVector<EventSummary> parseEventsList(const QByteArray& wpJson) {
    QVector<EventSummary> list;
    const auto doc = QJsonDocument::fromJson(wpJson);
    if (!doc.isArray()) return list;

    const QJsonArray arr = doc.array();
    list.reserve(arr.size());

    for (const auto& val : arr) {
        if (!val.isObject()) continue;
        const auto obj = val.toObject();
        const QString slug = obj.value(QLatin1StringView("slug")).toString().trimmed();
        bool isEvw = false;
        int num = 0;
        if (!parseEventSlug(slug, isEvw, num)) continue;

        EventSummary ev;
        ev.id = obj.value(QLatin1StringView("id")).toInt();
        ev.slug = slug;
        ev.title = decodeHtmlEntities(
            obj.value(QLatin1StringView("title")).toObject().value(QLatin1StringView("rendered")).toString().trimmed());
        ev.sortOrder = (isEvw ? 10000 : 0) + num;
        list.append(std::move(ev));
    }

    std::sort(list.begin(), list.end(), [](const EventSummary& a, const EventSummary& b) {
        return a.sortOrder > b.sortOrder;
    });
    return list;
}

EventDetail parseEventDetail(const QByteArray& wpJson) {
    EventDetail detail;
    const auto doc = QJsonDocument::fromJson(wpJson);
    QJsonObject obj;
    if (doc.isObject()) {
        obj = doc.object();
    } else if (doc.isArray() && !doc.array().isEmpty()) {
        obj = doc.array().first().toObject();
    } else {
        return detail;
    }

    detail.id = obj.value(QLatin1StringView("id")).toInt();
    detail.slug = obj.value(QLatin1StringView("slug")).toString();
    detail.title = decodeHtmlEntities(
        obj.value(QLatin1StringView("title")).toObject().value(QLatin1StringView("rendered")).toString().trimmed());

    const QString rawHtml = obj.value(QLatin1StringView("content")).toObject().value(QLatin1StringView("rendered")).toString();
    const QString html = stripHiddenAviaSections(rawHtml);

    // Extract "Live on ..." date line
    static const QRegularExpression dateRe(
        QStringLiteral("Live on\\s+[^<\\n\\.]+"),
        QRegularExpression::CaseInsensitiveOption);
    if (const auto dm = dateRe.match(html); dm.hasMatch()) {
        detail.dateLine = stripHtmlTags(dm.captured(0));
    }

    // Extract global timings from headings like "10:00 AM Local", "7:00 PM CET"
    static const QRegularExpression timeRe(
        QStringLiteral("<h[1-6][^>]*>\\s*(\\d{1,2}:\\d{2}\\s*(?:AM|PM)\\s*[A-Za-z]+)\\s*</h[1-6]>"),
        QRegularExpression::CaseInsensitiveOption);
    auto tit = timeRe.globalMatch(html);
    while (tit.hasNext()) {
        const QString t = stripHtmlTags(tit.next().captured(1));
        if (!t.isEmpty() && !detail.timings.contains(t)) {
            detail.timings.append(t);
        }
    }

    // Extract matchup posters from Avia masonry entries
    static const QRegularExpression masonryRe(
        QStringLiteral("<a\\b[^>]*class=[\"'][^\"']*av-masonry-entry[^\"']*[\"'][^>]*>(.*?)</a>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression hrefRe(QStringLiteral("href=[\"']([^\"']+)[\"']"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression titleAttrRe(QStringLiteral("title=[\"']([^\"']+)[\"']"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression ariaRe(QStringLiteral("aria-label=[\"']image\\s+([^\"']+)[\"']"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression imgSrcRe(QStringLiteral("<img\\b[^>]*src=[\"']([^\"']+)[\"']"), QRegularExpression::CaseInsensitiveOption);

    // Section headings ("Main Card Matches", "Extended Pass", "Preliminary Matches"…) in page order.
    static const QRegularExpression sectionHeadRe(
        QStringLiteral("<h[1-6][^>]*class=[\"'][^\"']*av-special-heading-tag[^\"']*[\"'][^>]*>(.*?)</h[1-6]>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression timeOnlyRe(
        QStringLiteral("^\\d{1,2}:\\d{2}"), QRegularExpression::CaseInsensitiveOption);
    QVector<QPair<qsizetype, QString>> sectionHeads;
    auto sit = sectionHeadRe.globalMatch(html);
    while (sit.hasNext()) {
        const auto sm = sit.next();
        const QString text = stripHtmlTags(sm.captured(1));
        if (text.isEmpty() || timeOnlyRe.match(text).hasMatch()) continue;
        if (text.compare(detail.title, Qt::CaseInsensitive) == 0) continue;
        sectionHeads.append({sm.capturedStart(0), text});
    }
    auto sectionAt = [&sectionHeads](qsizetype pos) -> QString {
        QString current;
        for (const auto& h : sectionHeads) {
            if (h.first > pos) break;
            current = h.second;
        }
        return current.isEmpty() ? QStringLiteral("Main Card") : current;
    };

    auto mit = masonryRe.globalMatch(html);
    while (mit.hasNext()) {
        const auto m = mit.next();
        const QString fullTag = m.captured(0);
        if (isHiddenAllDevices(fullTag)) {
            continue;
        }
        const QString inner = m.captured(1);

        QString imgUrl;
        if (const auto im = imgSrcRe.match(inner); im.hasMatch()) {
            imgUrl = im.captured(1);
        } else if (const auto hm = hrefRe.match(fullTag); hm.hasMatch()) {
            imgUrl = hm.captured(1);
        }
        if (imgUrl.isEmpty()) continue;

        QString title;
        if (const auto tm = titleAttrRe.match(fullTag); tm.hasMatch()) {
            title = decodeHtmlEntities(tm.captured(1).trimmed());
        } else if (const auto am = ariaRe.match(fullTag); am.hasMatch()) {
            title = decodeHtmlEntities(am.captured(1).trimmed());
        }
        if (title.isEmpty()) continue;

        Matchup mu;
        mu.title = title;
        mu.imageUrl = imgUrl;
        mu.section = sectionAt(m.capturedStart(0));
        detail.matchups.append(std::move(mu));
    }

    return detail;
}

QVector<RankingDivision> parseRankingsHtml(const QString& html) {
    QVector<RankingDivision> divisions;

    const bool hasDoubleQuote = html.contains(QLatin1String("class=\"evw-ranking-block\""));
    if (!hasDoubleQuote && !html.contains(QLatin1String("class='evw-ranking-block'"))) {
        return divisions;
    }

    static const QRegularExpression imgRe(QStringLiteral("<img\\b[^>]*src=[\"']([^\"']+)[\"']"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression champTitleRe(QStringLiteral("class=[\"']evw-champ-title[\"'][^>]*>(.*?)</div>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression champSubRe(QStringLiteral("<span[^>]*class=[\"'][^\"']*evw-champ-sub[^\"']*[\"'][^>]*>(.*?)</span>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression champNameRe(QStringLiteral("class=[\"']evw-champ-name[\"'][^>]*>(.*?)</h3>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression champCountryRe(QStringLiteral("class=[\"']evw-champ-country[\"'][^>]*>(.*?)</div>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression moveRe(QStringLiteral("<span[^>]*class=[\"'][^\"']*evw-rank-move[^\"']*[\"'][^>]*>(.*?)</span>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression labelRe(QStringLiteral("<span[^>]*class=[\"'][^\"']*evw-champ-label[^\"']*[\"'][^>]*>.*?</span>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);

    static const QRegularExpression rankRe(QStringLiteral("class=[\"']evw-rank[\"'][^>]*>(.*?)</div>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression nameRe(QStringLiteral("class=[\"']evw-athlete-name[\"'][^>]*>(.*?)</div>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression countryRe(QStringLiteral("class=[\"']evw-country[\"'][^>]*>(.*?)</div>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);

    const QLatin1StringView marker = hasDoubleQuote
        ? QLatin1StringView("class=\"evw-ranking-block\"")
        : QLatin1StringView("class='evw-ranking-block'");

    const QStringView htmlView(html);
    qsizetype blockStart = htmlView.indexOf(marker);
    while (blockStart >= 0) {
        const qsizetype contentStart = blockStart + marker.size();
        const qsizetype nextBlock = htmlView.indexOf(marker, contentStart);
        const QStringView block = (nextBlock >= 0)
            ? htmlView.sliced(contentStart, nextBlock - contentStart)
            : htmlView.sliced(contentStart);
        blockStart = nextBlock;

        RankingDivision div;

        if (const auto m = champTitleRe.matchView(block); m.hasMatch()) {
            QString rawTitle = m.captured(1);
            if (const auto sm = champSubRe.match(rawTitle); sm.hasMatch()) {
                div.weightSubtitle = stripHtmlTags(sm.captured(1));
                rawTitle.remove(sm.captured(0));
            }
            div.title = stripHtmlTags(rawTitle);
        }

        if (div.title.contains(QLatin1String("Right Arm"), Qt::CaseInsensitive)) {
            div.arm = QStringLiteral("Right");
        } else if (div.title.contains(QLatin1String("Left Arm"), Qt::CaseInsensitive)) {
            div.arm = QStringLiteral("Left");
        } else {
            div.arm = QStringLiteral("Other");
        }

        // Champion
        const qsizetype listPos = block.indexOf(QLatin1String("evw-ranking-list"));
        const QStringView champSection = listPos > 0 ? block.left(listPos) : block;
        RankedAthlete champ;
        champ.rank = 1;
        if (const auto im = imgRe.matchView(champSection); im.hasMatch()) {
            champ.photoUrl = im.captured(1);
        }
        if (const auto nm = champNameRe.matchView(champSection); nm.hasMatch()) {
            QString rawName = nm.captured(1);
            if (const auto mm = moveRe.match(rawName); mm.hasMatch()) {
                champ.movement = stripHtmlTags(mm.captured(1));
                rawName.remove(mm.captured(0));
            }
            rawName.remove(labelRe);
            champ.name = stripHtmlTags(rawName);
        }
        if (const auto cm = champCountryRe.matchView(champSection); cm.hasMatch()) {
            champ.country = stripHtmlTags(cm.captured(1));
        }
        div.champion = std::move(champ);

        // Contenders (zero-copy QStringView scan)
        static constexpr QLatin1StringView kItemMarker("evw-ranking-item");
        qsizetype itemPos = block.indexOf(kItemMarker, listPos > 0 ? listPos : 0);
        while (itemPos >= 0) {
            const qsizetype iStart = itemPos + kItemMarker.size();
            const qsizetype nextItem = block.indexOf(kItemMarker, iStart);
            const QStringView item = (nextItem >= 0)
                ? block.sliced(iStart, nextItem - iStart)
                : block.sliced(iStart);
            itemPos = nextItem;

            RankedAthlete ath;
            if (const auto rm = rankRe.matchView(item); rm.hasMatch()) {
                QString rawRank = rm.captured(1);
                if (const auto mm = moveRe.match(rawRank); mm.hasMatch()) {
                    ath.movement = stripHtmlTags(mm.captured(1));
                    rawRank.remove(mm.captured(0));
                }
                ath.rank = stripHtmlTags(rawRank).toInt();
            }
            if (const auto im = imgRe.matchView(item); im.hasMatch()) {
                ath.photoUrl = im.captured(1);
            }
            if (const auto nm = nameRe.matchView(item); nm.hasMatch()) {
                ath.name = stripHtmlTags(nm.captured(1));
            }
            if (const auto cm = countryRe.matchView(item); cm.hasMatch()) {
                ath.country = stripHtmlTags(cm.captured(1));
            }
            if (!ath.name.isEmpty()) {
                div.athletes.append(std::move(ath));
            }
        }

        if (!div.title.isEmpty() && (!div.champion.name.isEmpty() || !div.athletes.isEmpty())) {
            divisions.append(std::move(div));
        }
    }

    return divisions;
}

QVector<ResultEvent> parseResultsWpJson(const QByteArray& wpJson) {
    QVector<ResultEvent> events;
    const auto doc = QJsonDocument::fromJson(wpJson);
    QJsonObject obj;
    if (doc.isArray() && !doc.array().isEmpty()) {
        obj = doc.array().first().toObject();
    } else if (doc.isObject()) {
        obj = doc.object();
    } else {
        return events;
    }

    const QString rawHtml = obj.value(QStringLiteral("content")).toObject().value(QStringLiteral("rendered")).toString();
    const QString html = stripHiddenAviaSections(rawHtml);
    if (html.isEmpty()) return events;

    static const QRegularExpression headingRe(
        QStringLiteral("<h3\\b[^>]*class=[\"'][^\"']*av-special-heading-tag[^\"']*[\"'][^>]*>(.*?)</h3>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression subheadingRe(
        QStringLiteral("<div\\b[^>]*class=[\"'][^\"']*av-subheading[^\"']*[\"'][^>]*>(.*?)</div>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression textblockRe(
        QStringLiteral("<div\\b[^>]*class=[\"'][^\"']*avia_textblock[^\"']*[\"'][^>]*>(.*?)</div>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression matchLineRe(
        QStringLiteral("^(.+?)\\s+(\\d+\\s*-\\s*\\d+)\\s+(.+)$"));

    struct HeadingPos {
        qsizetype start;
        QString title;
    };
    QVector<HeadingPos> headings;
    auto hit = headingRe.globalMatchView(QStringView(html));
    while (hit.hasNext()) {
        const auto hm = hit.next();
        QString title = stripHtmlTags(hm.captured(1));
        if (!title.isEmpty()) {
            headings.append({hm.capturedStart(), std::move(title)});
        }
    }
    events.reserve(headings.size());

    const QStringView htmlView(html);
    for (qsizetype i = 0; i < headings.size(); ++i) {
        const qsizetype start = headings[i].start;
        const qsizetype end = (i + 1 < headings.size()) ? headings[i + 1].start : htmlView.size();
        const QStringView chunk = htmlView.sliced(start, end - start);

        ResultEvent ev;
        ev.title = std::move(headings[i].title);

        if (const auto sm = subheadingRe.matchView(chunk); sm.hasMatch()) {
            ev.dateLocation = stripHtmlTags(sm.captured(1));
        }

        auto tbit = textblockRe.globalMatchView(chunk);
        QVector<QString> lines;
        while (tbit.hasNext()) {
            const QStringView blockView = tbit.next().capturedView(1);
            lines.clear();
            const qsizetype bLen = blockView.size();
            qsizetype lineStart = 0;
            for (qsizetype bi = 0; bi <= bLen; ++bi) {
                bool isBreak = (bi == bLen);
                qsizetype skip = 0;
                if (!isBreak && blockView[bi] == QLatin1Char('<')) {
                    if (startsWithAsciiCI(blockView.sliced(bi), QLatin1StringView("<br"))) {
                        const qsizetype gt = blockView.indexOf(QLatin1Char('>'), bi + 3);
                        if (gt >= 0 && gt - bi <= 6) {
                            isBreak = true;
                            skip = (gt - bi) + 1;
                        }
                    } else if (startsWithAsciiCI(blockView.sliced(bi), QLatin1StringView("</p>"))) {
                        isBreak = true;
                        skip = 4;
                    }
                } else if (!isBreak && blockView[bi] == QLatin1Char('\n')) {
                    isBreak = true;
                    skip = 1;
                }
                if (isBreak) {
                    if (bi > lineStart) {
                        QString cleaned = stripHtmlTags(blockView.sliced(lineStart, bi - lineStart).toString());
                        if (!cleaned.isEmpty()) lines.append(std::move(cleaned));
                    }
                    lineStart = bi + skip;
                    if (skip > 1) bi += (skip - 1);
                }
            }

            // Avoid matching line li+1 twice by caching the next match result
            QRegularExpressionMatch nextMatch;
            bool hasNextMatchCached = false;
            for (qsizetype li = 0; li < lines.size(); ++li) {
                const QRegularExpressionMatch mm = hasNextMatchCached
                    ? nextMatch
                    : matchLineRe.match(lines[li]);
                hasNextMatchCached = false;
                if (!mm.hasMatch()) continue;

                MatchResult mr;
                mr.winner = mm.capturedView(1).trimmed().toString();
                QString sc = mm.captured(2).simplified();
                sc.remove(QLatin1Char(' '));
                mr.score = std::move(sc);
                mr.loser = mm.capturedView(3).trimmed().toString();
                if (li + 1 < lines.size()) {
                    nextMatch = matchLineRe.match(lines[li + 1]);
                    if (!nextMatch.hasMatch()) {
                        mr.division = lines[li + 1];
                        ++li;
                    } else {
                        hasNextMatchCached = true;
                    }
                }
                ev.matches.append(std::move(mr));
            }
        }

        if (!ev.matches.isEmpty() || !ev.dateLocation.isEmpty()) {
            events.append(std::move(ev));
        }
    }

    return events;
}

QHash<QString, QString> parseAthleteMediaJson(const QByteArray& wpJson) {
    QHash<QString, QString> map;
    const auto doc = QJsonDocument::fromJson(wpJson);
    if (!doc.isArray()) return map;

    const QJsonArray arr = doc.array();
    map.reserve(arr.size() * 2);

    for (const auto& val : arr) {
        if (!val.isObject()) continue;
        const auto obj = val.toObject();
        const QString rawTitle = obj.value(QLatin1StringView("title")).toObject().value(QLatin1StringView("rendered")).toString().trimmed();
        const QString url = obj.value(QLatin1StringView("source_url")).toString().trimmed();
        if (rawTitle.isEmpty() || url.isEmpty()) continue;

        const QString title = rawTitle.contains(QLatin1Char('&')) ? decodeHtmlEntities(rawTitle) : rawTitle;
        QStringView tv(title);
        const bool hasAthletePrefix = stripAthletePrefix(tv);
        if (!hasAthletePrefix) {
            if (tv.contains(QLatin1StringView(" vs "), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("evw"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("kott"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("banner"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("logo"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("sponsor"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("poster"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("ticket"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("pass"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("card"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("shirt"), Qt::CaseInsensitive) ||
                tv.contains(QLatin1StringView("merch"), Qt::CaseInsensitive)) {
                continue;
            }
        }
        stripAthleteSuffix(tv);

        const QString norm = normalizeAthleteName(tv.toString());
        if (norm.isEmpty()) continue;

        if (!map.contains(norm)) map.insert(norm, url);

        const qsizetype firstSpace = norm.indexOf(QLatin1Char(' '));
        if (firstSpace < 0) continue;

        QString compact;
        compact.reserve(norm.size());
        int wordCount = 1;
        qsizetype lastSpace = firstSpace;
        for (qsizetype i = 0; i < norm.size(); ++i) {
            const QChar c = norm[i];
            if (c == QLatin1Char(' ')) {
                ++wordCount;
                lastSpace = i;
            } else {
                compact.append(c);
            }
        }
        if (!compact.isEmpty() && !map.contains(compact)) {
            map.insert(std::move(compact), url);
        }

        if (wordCount >= 2 && wordCount <= 4 && lastSpace + 1 < norm.size()) {
            QString shortKey;
            shortKey.reserve(firstSpace + 1);
            shortKey.append(QStringView(norm).left(firstSpace));
            shortKey.append(norm[lastSpace + 1]);
            if (!map.contains(shortKey)) map.insert(std::move(shortKey), url);
        }
    }
    return map;
}

} // namespace evw
