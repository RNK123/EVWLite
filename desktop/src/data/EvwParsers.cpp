#include "data/EvwParsers.h"
#include "ui/UiUtils.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTime>
#include <QTimeZone>
#include <algorithm>
#include <limits>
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

// Parses ^(evw|kott?)-?(\d+)(?:-(?:matches|card|event))?$ case-insensitively.
bool parseEventSlugImpl(QStringView slug, bool& isEvw, int& num) noexcept {
    if (slug.size() < 3) return false;
    qsizetype i = 0;
    if (startsWithAsciiCI(slug, QLatin1StringView("evw"))) {
        isEvw = true;
        i = 3;
    } else if (startsWithAsciiCI(slug, QLatin1StringView("kott"))) {
        isEvw = false;
        i = 4;
    } else if (startsWithAsciiCI(slug, QLatin1StringView("kot"))) {
        isEvw = false;
        i = 3;
    } else {
        return false;
    }
    if (i < slug.size() && slug[i] == QLatin1Char('-')) ++i;

    const qsizetype digitStart = i;
    int val = 0;
    while (i < slug.size() && isAsciiDigitCh(slug[i].unicode())) {
        const int digit = slug[i].unicode() - u'0';
        if (val > (std::numeric_limits<int>::max() - digit) / 10) return false;
        val = val * 10 + digit;
        ++i;
    }
    if (i == digitStart) return false;
    if (i < slug.size()) {
        if (slug[i] != QLatin1Char('-')) return false;
        const QStringView rest = slug.sliced(i + 1);
        if (!startsWithAsciiCI(rest, QLatin1StringView("matches")) &&
            !startsWithAsciiCI(rest, QLatin1StringView("card")) &&
            !startsWithAsciiCI(rest, QLatin1StringView("event"))) {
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

template <typename EmitChar>
bool appendDecodedEntity(QStringView text, qsizetype amp, qsizetype& nextPos, EmitChar&& sink) noexcept {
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
                sink(QChar(static_cast<char16_t>(code)));
            } else {
                const uint v = code - 0x10000;
                sink(QChar(static_cast<char16_t>(0xD800 + (v >> 10))));
                sink(QChar(static_cast<char16_t>(0xDC00 + (v & 0x3FF))));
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
            sink(QChar(item.ch));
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

// Extracts the dynamic Avia post CSS URL (e.g. .../dynamic_avia/avia_posts_css/post-2009.css).
QString extractAviaCssUrlImpl(const QString& html) {
    static const QRegularExpression cssRe(
        QStringLiteral("<link\\b[^>]*href=[\"']([^\"']+\\.css[^\"']*)[\"']"),
        QRegularExpression::CaseInsensitiveOption);
    auto it = cssRe.globalMatchView(QStringView(html));
    QString fallback;
    while (it.hasNext()) {
        const QString url = decodeHtmlEntities(it.next().captured(1).trimmed());
        if (url.contains(QLatin1String("avia_posts_css/post-"), Qt::CaseInsensitive)) {
            return url;
        }
        if (fallback.isEmpty() && url.contains(QLatin1String("avia"), Qt::CaseInsensitive)) {
            fallback = url;
        }
    }
    return fallback;
}

QString extractHeroBgFromAviaCssImpl(const QString& css, const QString& sectionClass) {
    if (sectionClass.isEmpty() || css.isEmpty()) return {};
    static const QRegularExpression bgRe(
        QStringLiteral("background-image\\s*:\\s*url\\(\\s*['\"]?([^'\"\\)]+)['\"]?\\s*\\)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression blockRe(
        QRegularExpression::escape(sectionClass) + QStringLiteral("\\s*\\{([^}]*)\\}"),
        QRegularExpression::CaseInsensitiveOption);
    auto it = blockRe.globalMatch(css);
    while (it.hasNext()) {
        const QString block = it.next().captured(1);
        if (const auto m = bgRe.match(block); m.hasMatch()) {
            return m.captured(1).trimmed();
        }
    }
    return {};
}

QString stripSubheadingPrefixes(QString text) {
    text = text.trimmed();
    for (int i = 0; i < 4; ++i) {
        if (text.startsWith(QLatin1String("in "), Qt::CaseInsensitive)) {
            text = text.mid(3).trimmed();
        } else if (text.endsWith(QLatin1String(", starts in"), Qt::CaseInsensitive)) {
            text.chop(11);
            text = text.trimmed();
        } else if (text.endsWith(QLatin1String("starts in"), Qt::CaseInsensitive)) {
            text.chop(9);
            text = text.trimmed();
        } else {
            break;
        }
    }
    return text;
}

} // namespace

bool parseEventSlug(QStringView slug, bool& isEvw, int& num) noexcept {
    return parseEventSlugImpl(slug, isEvw, num);
}

QString extractAviaHeroCssUrl(const QString& html) {
    return extractAviaCssUrlImpl(html);
}

QString extractHeroBgFromAviaCss(const QString& css, const QString& sectionClass) {
    return extractHeroBgFromAviaCssImpl(css, sectionClass);
}

QString decodeHtmlEntities(QString text) {
    const qsizetype firstAmp = text.indexOf(QLatin1Char('&'));
    if (firstAmp < 0) {
        return text;
    }

    const QStringView view(text);
    QString out;
    out.reserve(text.size());
    const auto emitChar = [&out](QChar c) { out.append(c); };

    qsizetype pos = 0;
    for (qsizetype amp = firstAmp; amp >= 0; amp = text.indexOf(QLatin1Char('&'), pos)) {
        out += view.sliced(pos, amp - pos);
        qsizetype nextPos = amp;
        if (appendDecodedEntity(view, amp, nextPos, emitChar)) {
            pos = nextPos;
        } else {
            out += QLatin1Char('&');
            pos = amp + 1;
        }
    }

    out += view.sliced(pos);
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
            qsizetype nextPos = i;
            if (appendDecodedEntity(hv, i, nextPos, emitChar)) {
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
        if (!parseEventSlugImpl(slug, isEvw, num)) continue;

        EventSummary ev;
        ev.id = obj.value(QLatin1StringView("id")).toInt();
        ev.slug = slug;
        ev.modifiedIso = obj.value(QLatin1StringView("modified")).toString();
        ev.link = obj.value(QLatin1StringView("link")).toString();
        ev.title = decodeHtmlEntities(
            obj.value(QLatin1StringView("title")).toObject().value(QLatin1StringView("rendered")).toString().trimmed());
        ev.sortOrder = num * 2 + (isEvw ? 1 : 0);
        list.append(std::move(ev));
    }

    sortEventsList(list);
    return list;
}

void sortEventsList(QVector<EventSummary>& list) {
    std::sort(list.begin(), list.end(), [](const EventSummary& a, const EventSummary& b) {
        if (a.isUpcoming != b.isUpcoming) return a.isUpcoming > b.isUpcoming;
        const QStringView aDate = QStringView(a.modifiedIso).left(10);
        const QStringView bDate = QStringView(b.modifiedIso).left(10);
        if (aDate != bDate) return aDate > bDate;
        if (a.startTimeUtcMs != b.startTimeUtcMs) return a.startTimeUtcMs > b.startTimeUtcMs;
        return a.sortOrder > b.sortOrder;
    });
}

EventSummary parseHomeHeroEvent(const QString& html, const QString& cssOpt, qint64 nowUtcMs) {
    EventSummary hero;
    hero.id = 0;
    static const QRegularExpression sectionRe(
        QStringLiteral("<(?:div|section)\\b[^>]*(?:id=[\"']av_section_1[\"']|class=[\"'][^\"']*home-hero[^\"']*[\"'])[^>]*>"),
        QRegularExpression::CaseInsensitiveOption);
    const auto sm = sectionRe.match(html);
    if (!sm.hasMatch()) return hero;
    const qsizetype start = sm.capturedStart();
    const qsizetype end = html.indexOf(QLatin1String("av_section_2"), sm.capturedEnd());
    const QString section = html.mid(start, (end > 0 ? end : qMin(start + 12000, html.size())) - start);

    static const QRegularExpression avClassRe(QStringLiteral("av-[a-z0-9-]+"), QRegularExpression::CaseInsensitiveOption);
    QString sectionClass;
    if (const auto cm = avClassRe.match(sm.captured(0)); cm.hasMatch()) {
        sectionClass = cm.captured(0);
    }
    if (!cssOpt.isEmpty() && !sectionClass.isEmpty()) {
        hero.bannerUrl = extractHeroBgFromAviaCssImpl(cssOpt, sectionClass);
    }

    static const QRegularExpression titleRe(
        QStringLiteral("<h1\\b[^>]*>(.*?)</h1>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    if (const auto tm = titleRe.match(section); tm.hasMatch()) {
        hero.title = stripHtmlTags(tm.captured(1)).simplified();
    }

    static const QRegularExpression slugRe(
        QStringLiteral("\\b(EVW|KOTT?)[\\s-]*(\\d+)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    if (const auto m = slugRe.match(hero.title); m.hasMatch()) {
        const bool isEvw = m.captured(1).startsWith(QLatin1Char('E'), Qt::CaseInsensitive);
        hero.slug = (isEvw ? QStringLiteral("evw") : QStringLiteral("kot")) + m.captured(2);
    }
    bool heroIsEvw = false;
    int heroNum = 0;
    parseEventSlugImpl(hero.slug, heroIsEvw, heroNum);

    static const QRegularExpression subRe(
        QStringLiteral("<div\\b[^>]*class=[\"'][^\"']*av-subheading[^\"']*[\"'][^>]*>(.*?)</div>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    if (const auto m = subRe.match(section); m.hasMatch()) {
        hero.location = stripSubheadingPrefixes(stripHtmlTags(m.captured(1)));
    }

    auto extractDataAttr = [](const QString& tag, QLatin1StringView attr) -> QString {
        const QRegularExpression re(
            QStringLiteral("\\b%1\\s*=\\s*[\"']([^\"']*)[\"']").arg(attr),
            QRegularExpression::CaseInsensitiveOption);
        const auto m = re.match(tag);
        return m.hasMatch() ? m.captured(1).trimmed() : QString{};
    };
    static const QRegularExpression timerTagRe(
        QStringLiteral("<div\\b[^>]*av-countdown-timer[^>]*>"),
        QRegularExpression::CaseInsensitiveOption);
    if (const auto m = timerTagRe.match(section); m.hasMatch()) {
        const QString tag = m.captured(0);
        const int y = extractDataAttr(tag, QLatin1StringView("data-year")).toInt();
        const int mo = extractDataAttr(tag, QLatin1StringView("data-month")).toInt();
        const int d = extractDataAttr(tag, QLatin1StringView("data-day")).toInt();
        const int h = extractDataAttr(tag, QLatin1StringView("data-hour")).toInt();
        const int min = extractDataAttr(tag, QLatin1StringView("data-minute")).toInt();
        const int tzOffsetMin = extractDataAttr(tag, QLatin1StringView("data-timezone")).toInt();
        if (QDate::isValid(y, mo, d) && QTime::isValid(h, min, 0)) {
            const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();
            hero.startTimeUtcMs = QDateTime(QDate(y, mo, d), QTime(h, min), QTimeZone::UTC)
                                      .toMSecsSinceEpoch() - static_cast<qint64>(tzOffsetMin) * 60000;
            hero.isUpcoming = hero.startTimeUtcMs > now;
        }
    }

    auto hasMismatchedEventNum = [](const QString& url, int expectedNum) -> bool {
        if (expectedNum <= 0 || url.isEmpty()) return false;
        static const QRegularExpression numRe(
            QStringLiteral("(?:evw|kott?)-?(\\d+)"),
            QRegularExpression::CaseInsensitiveOption);
        auto nit = numRe.globalMatch(url);
        while (nit.hasNext()) {
            const int found = nit.next().captured(1).toInt();
            if (found > 0 && found != expectedNum) return true;
        }
        return false;
    };

    static const QRegularExpression linkRe(
        QStringLiteral("<a\\b[^>]*href=[\"']([^\"']+)[\"'][^>]*>(.*?)</a>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    auto it = linkRe.globalMatch(section);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString href = decodeHtmlEntities(m.captured(1).trimmed());
        const QString rawLabel = stripHtmlTags(m.captured(2)).simplified();
        const QString label = rawLabel.toLower();
        if (hasMismatchedEventNum(href, heroNum)) continue;
        if (label.contains(QLatin1String("ppv"))) {
            if (hero.ppvUrl.isEmpty()) hero.ppvUrl = href;
        } else if (label.contains(QLatin1String("ticket"))) {
            if (hero.ticketsUrl.isEmpty()) hero.ticketsUrl = href;
        } else if (label.contains(QLatin1String("detail"))) {
            if (hero.link.isEmpty()) hero.link = href;
        }
    }
    if (hero.link.isEmpty()) {
        hero.link = QStringLiteral("https://evwsports.com/");
    }
    return hero;
}

void mergeHeroEventIntoList(QVector<EventSummary>& events, const EventSummary& hero, qint64 nowUtcMs) {
    if (hero.slug.isEmpty() && hero.startTimeUtcMs <= 0) return;
    bool heroIsEvw = false;
    int heroNum = 0;
    const bool hasHeroNum = parseEventSlugImpl(hero.slug, heroIsEvw, heroNum);
    bool matched = false;
    for (auto& ev : events) {
        bool evIsEvw = false;
        int evNum = 0;
        const bool hasEvNum = parseEventSlugImpl(ev.slug, evIsEvw, evNum);
        const bool same = (!hero.slug.isEmpty() && ev.slug.compare(hero.slug, Qt::CaseInsensitive) == 0) ||
                          (hasHeroNum && hasEvNum && heroNum == evNum && heroIsEvw == evIsEvw);
        if (!same) continue;
        matched = true;
        if (!hero.bannerUrl.isEmpty()) ev.bannerUrl = hero.bannerUrl;
        if (!hero.location.isEmpty()) ev.location = hero.location;
        if (hero.startTimeUtcMs > 0) {
            ev.startTimeUtcMs = hero.startTimeUtcMs;
            ev.isUpcoming = hero.startTimeUtcMs > nowUtcMs;
        }
        if (!hero.ppvUrl.isEmpty()) ev.ppvUrl = hero.ppvUrl;
        if (!hero.ticketsUrl.isEmpty()) ev.ticketsUrl = hero.ticketsUrl;
        if (!hero.link.isEmpty()) ev.link = hero.link;
        if (!hero.title.isEmpty()) ev.title = hero.title;
        break;
    }
    if (!matched) {
        EventSummary synthetic = hero;
        synthetic.id = 0;
        synthetic.isUpcoming = hero.startTimeUtcMs > nowUtcMs;
        if (synthetic.link.isEmpty()) synthetic.link = QStringLiteral("https://evwsports.com/");
        events.prepend(std::move(synthetic));
    }
    sortEventsList(events);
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
    const QStringView htmlView(html);

    // Extract "Live on ..." date line
    static const QRegularExpression dateRe(
        QStringLiteral("Live on\\s+[^<\\n]+"),
        QRegularExpression::CaseInsensitiveOption);
    if (const auto dm = dateRe.matchView(htmlView); dm.hasMatch()) {
        QString s = stripHtmlTags(dm.capturedView(0).toString()).trimmed();
        while (s.endsWith(QLatin1Char('.'))) s.chop(1);
        detail.dateLine = s;
    }

    // Extract global timings from headings like "10:00 AM Local", "7:00 PM CET"
    static const QRegularExpression timeRe(
        QStringLiteral("<h[1-6][^>]*>\\s*(\\d{1,2}:\\d{2}\\s*(?:AM|PM)\\s*[A-Za-z]+)\\s*</h[1-6]>"),
        QRegularExpression::CaseInsensitiveOption);
    auto tit = timeRe.globalMatchView(htmlView);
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
    auto sit = sectionHeadRe.globalMatchView(htmlView);
    while (sit.hasNext()) {
        const auto sm = sit.next();
        const QString text = stripHtmlTags(sm.captured(1));
        if (text.isEmpty() || timeOnlyRe.match(text).hasMatch()) continue;
        if (text.compare(detail.title, Qt::CaseInsensitive) == 0) continue;
        sectionHeads.append({sm.capturedStart(0), text});
    }
    const QString defaultSection = QStringLiteral("Main Card");
    qsizetype sectionCursor = 0;

    auto mit = masonryRe.globalMatchView(htmlView);
    while (mit.hasNext()) {
        const auto m = mit.next();
        const QStringView fullTag = m.capturedView(0);
        if (isHiddenAllDevices(fullTag)) {
            continue;
        }
        const QStringView inner = m.capturedView(1);

        QString imgUrl;
        if (const auto im = imgSrcRe.matchView(inner); im.hasMatch()) {
            imgUrl = im.captured(1);
        } else if (const auto hm = hrefRe.matchView(fullTag); hm.hasMatch()) {
            imgUrl = hm.captured(1);
        }
        if (imgUrl.isEmpty()) continue;

        QString title;
        if (const auto tm = titleAttrRe.matchView(fullTag); tm.hasMatch()) {
            title = decodeHtmlEntities(tm.captured(1).trimmed());
        } else if (const auto am = ariaRe.matchView(fullTag); am.hasMatch()) {
            title = decodeHtmlEntities(am.captured(1).trimmed());
        }
        if (title.isEmpty()) continue;

        const qsizetype matchPos = m.capturedStart(0);
        while (sectionCursor < sectionHeads.size() && sectionHeads[sectionCursor].first <= matchPos) {
            ++sectionCursor;
        }

        Matchup mu;
        mu.title = title;
        mu.imageUrl = imgUrl;
        mu.section = sectionCursor > 0 ? sectionHeads[sectionCursor - 1].second : defaultSection;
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
