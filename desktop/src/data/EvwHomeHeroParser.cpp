#include "data/EvwParsers.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTime>
#include <QTimeZone>
#include <QUrl>
#include <algorithm>

namespace evw {
namespace {

bool isAllowedEvwHttpsUrl(const QString& rawUrl) {
    const QUrl url(rawUrl);
    if (!url.isValid() || url.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString host = url.host().toLower();
    return host == QLatin1String("evwsports.com") || host.endsWith(QLatin1String(".evwsports.com"));
}

bool isEvwHomepageRootUrl(const QString& rawUrl) {
    const QUrl url(rawUrl.trimmed());
    if (!url.isValid()) return true;
    const QString host = url.host().toLower();
    const QString path = url.path();
    return (host == QLatin1String("evwsports.com") || host == QLatin1String("www.evwsports.com")) &&
           (path.isEmpty() || path == QLatin1String("/"));
}

// Extracts the dynamic Avia post CSS URL (e.g. https://evwsports.com/.../dynamic_avia/avia_posts_css/post-2009.css).
// Enforces https:// scheme and evwsports.com (or *.evwsports.com) host allowlist.
QString extractAviaCssUrlImpl(const QString& html) {
    static const QRegularExpression cssRe(
        QStringLiteral("<link\\b[^>]*href=[\"']([^\"']+\\.css[^\"']*)[\"']"),
        QRegularExpression::CaseInsensitiveOption);
    auto it = cssRe.globalMatchView(QStringView(html));
    QString fallback;
    while (it.hasNext()) {
        const QString url = decodeHtmlEntities(it.next().captured(1).trimmed());
        if (!isAllowedEvwHttpsUrl(url)) {
            continue;
        }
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

QString extractAviaHeroCssUrl(const QString& html) {
    return extractAviaCssUrlImpl(html);
}

QString extractHeroBgFromAviaCss(const QString& css, const QString& sectionClass) {
    return extractHeroBgFromAviaCssImpl(css, sectionClass);
}

static qint64 eventRecencySortKey(const EventSummary& ev) {
    if (ev.startTimeUtcMs > 0) return ev.startTimeUtcMs;
    if (ev.modifiedIso.isEmpty()) return 0;
    QDateTime dt = QDateTime::fromString(ev.modifiedIso.left(19), Qt::ISODate);
    if (!dt.isValid()) dt = QDateTime::fromString(ev.modifiedIso.left(10), QStringLiteral("yyyy-MM-dd"));
    if (dt.isValid()) {
        dt.setTimeZone(QTimeZone::utc());
        return dt.toMSecsSinceEpoch();
    }
    return 0;
}

void sortEventsList(QVector<EventSummary>& list) {
    std::sort(list.begin(), list.end(), [](const EventSummary& a, const EventSummary& b) {
        if (a.isUpcoming != b.isUpcoming) return a.isUpcoming > b.isUpcoming;
        const qint64 aKey = eventRecencySortKey(a);
        const qint64 bKey = eventRecencySortKey(b);
        if (aKey != bKey) return aKey > bKey;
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

    bool heroIsEvw = false;
    int heroNum = 0;
    if (parseEventTitleOrSlug(hero.title, heroIsEvw, heroNum)) {
        hero.slug = (heroIsEvw ? QStringLiteral("evw") : QStringLiteral("kot")) + QString::number(heroNum);
        hero.sortOrder = heroNum * 2 + (heroIsEvw ? 1 : 0);
    }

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

    if (hero.slug.isEmpty() && !hero.title.isEmpty() && hero.isUpcoming) {
        QString ascii;
        for (const QChar c : hero.title) {
            const char16_t u = c.unicode();
            if (u < 128 && ( (u >= u'a' && u <= u'z') || (u >= u'A' && u <= u'Z') || (u >= u'0' && u <= u'9') )) {
                ascii.append(QChar(static_cast<char16_t>(u >= u'A' && u <= u'Z' ? u + 32 : u)));
            } else if (u == u' ' || u == u'-' || u == u'_') {
                if (!ascii.isEmpty() && !ascii.endsWith(QLatin1Char('-'))) ascii.append(QLatin1Char('-'));
            }
        }
        while (ascii.startsWith(QLatin1Char('-'))) ascii.remove(0, 1);
        while (ascii.endsWith(QLatin1Char('-'))) ascii.chop(1);
        if (!ascii.isEmpty()) hero.slug = QStringLiteral("hero-") + ascii;
    }
    auto hasMismatchedEventNum = [](const QString& url, int expectedNum) -> bool {
        if (expectedNum <= 0 || url.isEmpty()) return false;
        static const QRegularExpression numRe(
            QStringLiteral("(?:evw|east-vs-west|kott?|king-of-the-table)-?(\\d+)"),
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
    const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();
    auto tryParse = [](const QString& text, bool& isEvw, int& num) -> bool {
        if (parseEventSlug(text, isEvw, num)) return true;
        return parseEventTitleOrSlug(text, isEvw, num);
    };
    bool heroIsEvw = false;
    int heroNum = 0;
    bool hasHeroNum = tryParse(hero.slug, heroIsEvw, heroNum);
    if (!hasHeroNum) hasHeroNum = tryParse(hero.title, heroIsEvw, heroNum);

    bool matched = false;
    for (auto& ev : events) {
        bool evIsEvw = false;
        int evNum = 0;
        bool hasEvNum = tryParse(ev.slug, evIsEvw, evNum);
        if (!hasEvNum) hasEvNum = tryParse(ev.title, evIsEvw, evNum);
        const bool same = (!hero.slug.isEmpty() && ev.slug.compare(hero.slug, Qt::CaseInsensitive) == 0) ||
                          (hasHeroNum && hasEvNum && heroNum == evNum && heroIsEvw == evIsEvw);
        if (!same) continue;
        matched = true;
        if (!hero.bannerUrl.isEmpty()) ev.bannerUrl = hero.bannerUrl;
        if (!hero.location.isEmpty()) ev.location = hero.location;
        if (hero.startTimeUtcMs > 0) {
            ev.startTimeUtcMs = hero.startTimeUtcMs;
            ev.isUpcoming = hero.startTimeUtcMs > now;
        }
        if (!hero.ppvUrl.isEmpty()) ev.ppvUrl = hero.ppvUrl;
        if (!hero.ticketsUrl.isEmpty()) ev.ticketsUrl = hero.ticketsUrl;
        if (!hero.link.isEmpty() && !isEvwHomepageRootUrl(hero.link)) ev.link = hero.link;
        if (!hero.title.isEmpty()) ev.title = hero.title;
        break;
    }
    if (!matched) {
        EventSummary synthetic = hero;
        synthetic.id = 0;
        synthetic.isUpcoming = hero.startTimeUtcMs > now;
        if (synthetic.link.isEmpty()) synthetic.link = QStringLiteral("https://evwsports.com/");
        events.prepend(std::move(synthetic));
    }
    sortEventsList(events);
}

static qint64 parseTribeDateMs(const QJsonValue& v) {
    if (v.isDouble()) return static_cast<qint64>(v.toDouble() * 1000.0);
    if (!v.isString()) return 0;
    QString s = v.toString().trimmed();
    if (s.isEmpty()) return 0;
    // Try ISO with Z
    if (s.endsWith(QLatin1Char('Z'))) {
        QDateTime dt = QDateTime::fromString(s, Qt::ISODate);
        if (dt.isValid()) return dt.toMSecsSinceEpoch();
    }
    // Try "yyyy-MM-dd HH:mm:ss"
    QDateTime dt = QDateTime::fromString(s, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    if (dt.isValid()) {
        dt.setTimeZone(QTimeZone::utc());
        return dt.toMSecsSinceEpoch();
    }
    dt = QDateTime::fromString(s, Qt::ISODate);
    if (dt.isValid()) return dt.toMSecsSinceEpoch();
    return 0;
}

QVector<EventSummary> parseTribeEventsJson(const QByteArray& tribeJson, qint64 nowUtcMs) {
    QVector<EventSummary> out;
    const auto doc = QJsonDocument::fromJson(tribeJson);
    QJsonArray arr;
    if (doc.isArray()) arr = doc.array();
    else if (doc.isObject()) {
        const auto obj = doc.object();
        if (obj.contains(QLatin1String("events")) && obj.value(QLatin1String("events")).isArray())
            arr = obj.value(QLatin1String("events")).toArray();
        else if (obj.contains(QLatin1String("data")) && obj.value(QLatin1String("data")).isArray())
            arr = obj.value(QLatin1String("data")).toArray();
    }
    const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();

    for (const auto& val : arr) {
        if (!val.isObject()) continue;
        const auto o = val.toObject();
        EventSummary ev;
        // tribe id
        int tribeId = 0;
        if (o.contains(QLatin1String("id"))) {
            if (o.value(QLatin1String("id")).isDouble()) tribeId = o.value(QLatin1String("id")).toInt();
            else tribeId = o.value(QLatin1String("id")).toString().toInt();
        }
        ev.id = tribeId; // temporary; merge converts if needed

        // title
        QString title;
        const auto tVal = o.value(QLatin1String("title"));
        if (tVal.isString()) title = tVal.toString();
        else if (tVal.isObject()) title = tVal.toObject().value(QLatin1String("rendered")).toString();
        ev.title = decodeHtmlEntities(title.trimmed());

        // slug
        QString slug = o.value(QLatin1String("slug")).toString().trimmed();
        if (slug.isEmpty()) {
            bool isEvw = false; int num = 0;
            if (parseEventTitleOrSlug(ev.title, isEvw, num)) {
                slug = (isEvw ? QStringLiteral("evw") : QStringLiteral("kot")) + QString::number(num);
            }
        }
        ev.slug = slug;

        // start time
        qint64 startMs = 0;
        for (const char* key : {"utc_start_date", "start_date_utc", "start_utc", "start", "start_date", "date", "dateTime"}) {
            if (o.contains(QLatin1String(key))) {
                startMs = parseTribeDateMs(o.value(QLatin1String(key)));
                if (startMs > 0) break;
            }
        }
        ev.startTimeUtcMs = startMs;
        ev.isUpcoming = (startMs > 0) ? (startMs > now) : false;

        // location
        if (o.contains(QLatin1String("location"))) {
            const auto loc = o.value(QLatin1String("location"));
            if (loc.isString()) ev.location = loc.toString().trimmed();
            else if (loc.isObject()) {
                const auto lo = loc.toObject();
                if (lo.contains(QLatin1String("full"))) ev.location = lo.value(QLatin1String("full")).toString().trimmed();
                else if (lo.contains(QLatin1String("city"))) ev.location = lo.value(QLatin1String("city")).toString().trimmed();
            }
        }
        if (ev.location.isEmpty()) {
            for (const char* key : {"venue", "city"}) {
                if (o.contains(QLatin1String(key)) && o.value(QLatin1String(key)).isString()) {
                    ev.location = o.value(QLatin1String(key)).toString().trimmed();
                    break;
                }
            }
        }

        // link
        if (o.contains(QLatin1String("url")) && o.value(QLatin1String("url")).isString()) ev.link = o.value(QLatin1String("url")).toString().trimmed();
        else if (o.contains(QLatin1String("link")) && o.value(QLatin1String("link")).isString()) ev.link = o.value(QLatin1String("link")).toString().trimmed();

        // banner
        if (o.contains(QLatin1String("image")) && o.value(QLatin1String("image")).isString()) ev.bannerUrl = o.value(QLatin1String("image")).toString().trimmed();
        else if (o.contains(QLatin1String("bannerUrl")) && o.value(QLatin1String("bannerUrl")).isString()) ev.bannerUrl = o.value(QLatin1String("bannerUrl")).toString().trimmed();

        // filter: recognized EVW/KOTT or upcoming future
        bool isEvw = false; int num = 0;
        const bool recognized = parseEventSlug(ev.slug, isEvw, num) || parseEventTitleOrSlug(ev.title, isEvw, num) || parseEventTitleOrSlug(ev.slug, isEvw, num);
        if (!recognized && !ev.isUpcoming) continue;
        if (recognized) {
            if (num > 0) ev.sortOrder = num * 2 + (isEvw ? 1 : 0);
        }
        if (ev.link.isEmpty()) ev.link = QStringLiteral("https://evwsports.com/");
        out.append(std::move(ev));
    }
    return out;
}

void mergeTribeEventsIntoList(QVector<EventSummary>& events, const QVector<EventSummary>& tribeEvents, qint64 nowUtcMs) {
    const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();
    auto tryParse = [](const QString& text, bool& isEvw, int& num) -> bool {
        if (parseEventSlug(text, isEvw, num)) return true;
        return parseEventTitleOrSlug(text, isEvw, num);
    };

    for (const auto& tribe : tribeEvents) {
        // find matching existing WP/hero event
        bool tribeIsEvw = false; int tribeNum = 0;
        bool hasTribeNum = tryParse(tribe.slug, tribeIsEvw, tribeNum);
        if (!hasTribeNum) hasTribeNum = tryParse(tribe.title, tribeIsEvw, tribeNum);

        int matchIndex = -1;
        for (int i = 0; i < events.size(); ++i) {
            bool evIsEvw = false; int evNum = 0;
            bool hasEvNum = tryParse(events[i].slug, evIsEvw, evNum);
            if (!hasEvNum) hasEvNum = tryParse(events[i].title, evIsEvw, evNum);
            const bool sameSlug = !tribe.slug.isEmpty() && events[i].slug.compare(tribe.slug, Qt::CaseInsensitive) == 0;
            const bool sameNum = hasTribeNum && hasEvNum && tribeNum == evNum && tribeIsEvw == evIsEvw;
            if (sameSlug || sameNum) { matchIndex = i; break; }
        }

        if (matchIndex >= 0) {
            auto& ev = events[matchIndex];
            if (!tribe.bannerUrl.isEmpty()) ev.bannerUrl = tribe.bannerUrl;
            if (!tribe.location.isEmpty()) ev.location = tribe.location;
            if (tribe.startTimeUtcMs > 0) {
                ev.startTimeUtcMs = tribe.startTimeUtcMs;
                ev.isUpcoming = tribe.startTimeUtcMs > now;
            }
            if (!tribe.ppvUrl.isEmpty()) ev.ppvUrl = tribe.ppvUrl;
            if (!tribe.ticketsUrl.isEmpty()) ev.ticketsUrl = tribe.ticketsUrl;
            if (!tribe.link.isEmpty() && tribe.link != QStringLiteral("https://evwsports.com/")) ev.link = tribe.link;
            if (!tribe.title.isEmpty()) ev.title = tribe.title;
        } else {
            EventSummary synthetic = tribe;
            if (synthetic.id >= 0) synthetic.id = -100000 - (tribe.id > 0 ? tribe.id : 0);
            // ensure negative
            if (synthetic.id >= 0) synthetic.id = -100000;
            synthetic.isUpcoming = tribe.startTimeUtcMs > 0 ? tribe.startTimeUtcMs > now : tribe.isUpcoming;
            if (synthetic.link.isEmpty()) synthetic.link = QStringLiteral("https://evwsports.com/");
            events.prepend(std::move(synthetic));
        }
    }
    sortEventsList(events);
}

} // namespace evw
