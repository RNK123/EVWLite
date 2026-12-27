#include "data/EvwParsers.h"

#include <QDate>
#include <QDateTime>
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
    parseEventSlug(hero.slug, heroIsEvw, heroNum);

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
    const bool hasHeroNum = parseEventSlug(hero.slug, heroIsEvw, heroNum);
    bool matched = false;
    for (auto& ev : events) {
        bool evIsEvw = false;
        int evNum = 0;
        const bool hasEvNum = parseEventSlug(ev.slug, evIsEvw, evNum);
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

} // namespace evw
