#include "data/CacheStore.h"
#include "data/EvwParsers.h"
#include "ui/SmoothScroll.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"

#include <QDateTime>
#include <QDir>
#include <QTemporaryDir>
#include <QTimeZone>
#include <iostream>

#define ASSERT_TRUE(cond)                                                          \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << "FAIL at line " << __LINE__ << ": " #cond << "\n";        \
            return 1;                                                              \
        }                                                                          \
    } while (0)

int main() {
    // 1. Test events list parser
    const QByteArray eventsJson = R"JSON([
        {"id":24754,"slug":"evw28","title":{"rendered":"EVW28"},"modified":"2026-11-26","link":"https://evwsports.com/evw28/"},
        {"id":24632,"slug":"evw27-prediction-contest","title":{"rendered":"Contest"},"modified":"2026-10-13","link":""},
        {"id":15584,"slug":"kot14","title":{"rendered":"KoT14 Matches"},"modified":"2025-04-27","link":"https://evwsports.com/kot14/"}
    ])JSON";
    const auto events = evw::parseEventsList(eventsJson);
    ASSERT_TRUE(events.size() == 2);
    ASSERT_TRUE(events[0].slug == QLatin1String("evw28"));
    ASSERT_TRUE(events[1].slug == QLatin1String("kot14"));

    // 2. Test event detail parser (including skipping hidden avia-sections)
    const QByteArray detailJson = R"JSON({
        "id": 24754,
        "slug": "evw28",
        "title": {"rendered": "EVW28"},
        "link": "https://evwsports.com/evw28/",
        "content": {"rendered": "<p>Live on December 19, 2026.</p><h4>7:00 PM CET</h4><div class='avia-section av-vis'><a class='av-masonry-entry' title=\"Devon Larratt vs Kamil Jablonski\" href=\"https://evwsports.com/img.jpg\"><img src=\"https://evwsports.com/img.jpg\"></a></div><div class='avia-section av-desktop-hide av-medium-hide av-small-hide av-mini-hide'><a class='av-masonry-entry' title=\"EVW27 Leftover Match\" href=\"https://evwsports.com/old.jpg\"><img src=\"https://evwsports.com/old.jpg\"></a></div>"}
    })JSON";
    const auto detail = evw::parseEventDetail(detailJson);
    ASSERT_TRUE(detail.id == 24754);
    ASSERT_TRUE(detail.timings.size() == 1);
    ASSERT_TRUE(detail.matchups.size() == 1);
    ASSERT_TRUE(detail.matchups[0].title == QLatin1String("Devon Larratt vs Kamil Jablonski"));
    ASSERT_TRUE(evw::matchTierFromText(detail.matchups[0].section) == evw::MatchTier::Main);

    // 2b. Fight card tiers (Main Card / Extended Pass / Preliminaries) follow section headings
    const QByteArray tieredJson = R"JSON({
        "id": 24754, "slug": "evw28", "title": {"rendered": "EVW28"}, "link": "",
        "content": {"rendered": "<h1 class='av-special-heading-tag'>EVW28</h1><h2 class='av-special-heading-tag'>10:00 AM Local</h2><h2 class='av-special-heading-tag'>Main Card Matches</h2><a class='av-masonry-entry' title=\"A vs B\" href=\"https://x/a.jpg\"><img src=\"https://x/a.jpg\"></a><h2 class='av-special-heading-tag'>Extended Pass</h2><a class='av-masonry-entry' title=\"C vs D\" href=\"https://x/c.jpg\"><img src=\"https://x/c.jpg\"></a><a class='av-masonry-entry' title=\"E vs F\" href=\"https://x/e.jpg\"><img src=\"https://x/e.jpg\"></a><h2 class='av-special-heading-tag'>Preliminary Matches</h2><a class='av-masonry-entry' title=\"G vs H\" href=\"https://x/g.jpg\"><img src=\"https://x/g.jpg\"></a>"}
    })JSON";
    const auto tiered = evw::parseEventDetail(tieredJson);
    ASSERT_TRUE(tiered.matchups.size() == 4);
    ASSERT_TRUE(evw::matchTierFromText(tiered.matchups[0].section) == evw::MatchTier::Main);
    ASSERT_TRUE(evw::matchTierFromText(tiered.matchups[1].section) == evw::MatchTier::Extended);
    ASSERT_TRUE(evw::matchTierFromText(tiered.matchups[2].section) == evw::MatchTier::Extended);
    ASSERT_TRUE(evw::matchTierFromText(tiered.matchups[3].section) == evw::MatchTier::Prelim);
    ASSERT_TRUE(evw::matchTierFromText(QStringLiteral("East vs West 28 - Extended Pass")) == evw::MatchTier::Extended);
    ASSERT_TRUE(evw::matchTierFromText(QStringLiteral("East vs West 28 - Main Card")) == evw::MatchTier::Main);

    // 3. Test rankings parser
    const QString rankingsHtml = QStringLiteral(R"HTML(
        <div class="evw-ranking-block">
          <div class="evw-champion-header">
            <div class="evw-champion-image"><img src="https://evwsports.com/vitaly.webp"></div>
            <div class="evw-champ-title">Right Arm Super Heavyweight<span class="evw-champ-sub">(115kg+)</span></div>
            <h3 class="evw-champ-name"><span class="evw-champ-label">World Champion</span>Vitaly Laletin <span class="evw-rank-move">▲4</span></h3>
            <div class="evw-champ-country">Russia</div>
          </div>
          <div class="evw-ranking-list">
            <div class="evw-ranking-item">
              <div class="evw-rank">2</div>
              <div class="evw-athlete-photo"><img src="https://evwsports.com/devon.webp"></div>
              <div class="evw-athlete-name">Devon Larratt</div>
              <div class="evw-country">Canada</div>
            </div>
          </div>
        </div>
    )HTML");
    const auto divs = evw::parseRankingsHtml(rankingsHtml);
    ASSERT_TRUE(divs.size() == 1);
    ASSERT_TRUE(divs[0].title == QLatin1String("Right Arm Super Heavyweight"));
    ASSERT_TRUE(divs[0].weightSubtitle == QLatin1String("(115kg+)"));
    ASSERT_TRUE(divs[0].arm == QLatin1String("Right"));
    ASSERT_TRUE(divs[0].champion.name == QLatin1String("Vitaly Laletin"));
    ASSERT_TRUE(divs[0].athletes.size() == 1);
    ASSERT_TRUE(divs[0].athletes[0].rank == 2);

    // 4. Test results parser (including skipping hidden avia-sections)
    const QByteArray resultsJson = R"JSON([{
        "content": {"rendered": "<div class='avia-section av-vis'><h3 class='av-special-heading-tag'>East vs West <strong>27</strong></h3><div class='av-subheading'><p><strong>October 24, 2026 – Budapest</strong></p></div><div class='avia_textblock'><p>Peter Čeleš <strong>3-0</strong> Omer Dror<br /><small>Left Arm Middleweight</small></p></div></div><div class='avia-section av-desktop-hide av-medium-hide av-small-hide av-mini-hide'><h3 class='av-special-heading-tag'>Hidden Event</h3><div class='avia_textblock'><p>Foo <strong>3-0</strong> Bar</p></div></div>"}
    }])JSON";
    const auto res = evw::parseResultsWpJson(resultsJson);
    ASSERT_TRUE(res.size() == 1);
    ASSERT_TRUE(res[0].matches.size() == 1);
    ASSERT_TRUE(res[0].matches[0].winner == QStringLiteral("Peter Čeleš"));
    ASSERT_TRUE(res[0].matches[0].score == QLatin1String("3-0"));

    // 5. Test athlete media JSON parser
    const QByteArray mediaJson = R"JSON([
        {"title":{"rendered":"EVW-Athletes-LevanS"},"source_url":"https://evwsports.com/levan.webp"},
        {"title":{"rendered":"EvW6-Athletes-John-80x80"},"source_url":"https://evwsports.com/john.jpg"},
        {"title":{"rendered":"Barbora Bajčiová"},"source_url":"https://evwsports.com/barbora.webp"},
        {"title":{"rendered":"EVW28 Main Banner"},"source_url":"https://evwsports.com/banner.jpg"}
    ])JSON";
    const auto media = evw::parseAthleteMediaJson(mediaJson);
    ASSERT_TRUE(media.value(QStringLiteral("levans")) == QLatin1String("https://evwsports.com/levan.webp"));
    ASSERT_TRUE(media.value(QStringLiteral("john")) == QLatin1String("https://evwsports.com/john.jpg"));
    ASSERT_TRUE(media.value(QStringLiteral("barbora bajciova")) == QLatin1String("https://evwsports.com/barbora.webp"));
    ASSERT_TRUE(media.value(QStringLiteral("barborab")) == QLatin1String("https://evwsports.com/barbora.webp"));
    ASSERT_TRUE(!media.contains(QStringLiteral("evw28 main banner")));

    // 6. Test CacheStore (including path sanitization for traversal, backslashes, control chars)
    QTemporaryDir tmpDir;
    evw::CacheStore cache(tmpDir.path());
    cache.saveJson(QStringLiteral("test_key"), QByteArray("hello"));
    bool stale = true;
    const QByteArray loaded = cache.loadJson(QStringLiteral("test_key"), 60, &stale);
    ASSERT_TRUE(loaded == QByteArray("hello"));
    ASSERT_TRUE(!stale);

    const QString badKey = QStringLiteral("../dir\\sub\r\nkey");
    cache.saveJson(badKey, QByteArray("safe"));
    ASSERT_TRUE(cache.loadJson(badKey, 60) == QByteArray("safe"));
    const QStringList jsonFiles = QDir(tmpDir.path() + QStringLiteral("/json")).entryList(QDir::Files);
    ASSERT_TRUE(jsonFiles.size() == 2);
    for (const QString& fname : jsonFiles) {
        ASSERT_TRUE(!fname.contains(QLatin1String("..")));
        ASSERT_TRUE(!fname.contains(QLatin1Char('\\')));
        ASSERT_TRUE(!fname.contains(QLatin1Char('\r')));
        ASSERT_TRUE(!fname.contains(QLatin1Char('\n')));
    }

    // 7. Test formatPlaybackTime
    ASSERT_TRUE(evw::formatPlaybackTime(19100.0) == QLatin1String("5:18:20"));
    ASSERT_TRUE(evw::formatPlaybackTime(245.0) == QLatin1String("4:05"));
    ASSERT_TRUE(evw::formatPlaybackTime(-5.0) == QLatin1String("0:00"));

    // 8. Test decodeHtmlEntities & stripHtmlTags edge cases
    ASSERT_TRUE(evw::decodeHtmlEntities(QStringLiteral("plain text")) == QLatin1String("plain text"));
    ASSERT_TRUE(evw::decodeHtmlEntities(QStringLiteral("A &amp; B &#38; &#x26; &#9999999;")) == QLatin1String("A & B & & &#9999999;"));
    ASSERT_TRUE(evw::decodeHtmlEntities(QStringLiteral("D&apos;Angelo &ndash; &mdash; &rsquo; &ldquo;hi&rdquo; &hellip; &unknown;"))
                == QStringLiteral("D'Angelo \u2013 \u2014 \u2019 \u201Chi\u201D \u2026 &unknown;"));
    ASSERT_TRUE(evw::stripHtmlTags(QStringLiteral("  <p>Hello <b>World</b></p> <div class='x")) == QLatin1String("Hello World"));
    ASSERT_TRUE(evw::stripHtmlTags(QStringLiteral("5 < 10 &amp; 10")) == QLatin1String("5 < 10 & 10"));

    // 9. Test parseEventsList edge cases
    ASSERT_TRUE(evw::parseEventsList(QByteArray("not json")).isEmpty());
    ASSERT_TRUE(evw::parseEventsList(QByteArray(R"([{"id":1,"slug":"about-us","title":{"rendered":"About"}}])")).isEmpty());

    // 10. Test CacheStore image save/load & pruneImageCacheDir
    cache.saveImage(QStringLiteral("https://example.com/empty.png"), QByteArray());
    ASSERT_TRUE(cache.loadImage(QStringLiteral("https://example.com/empty.png")).isEmpty());
    cache.saveImage(QStringLiteral("https://example.com/a.png"), QByteArray(1024, 'A'));
    cache.saveImage(QStringLiteral("https://example.com/b.png"), QByteArray(1024, 'B'));
    cache.saveImage(QStringLiteral("https://example.com/c.png"), QByteArray(1024, 'C'));
    evw::CacheStore::pruneImageCacheDir(cache.imageDir(), 1500, 3600);
    int remaining = 0;
    for (const auto* u : {"https://example.com/a.png", "https://example.com/b.png", "https://example.com/c.png"}) {
        if (!cache.loadImage(QString::fromLatin1(u)).isEmpty()) ++remaining;
    }
    ASSERT_TRUE(remaining == 1);

    // 11. Test cleanDateSubtitle (trailing z/Z/UTC/GMT and stray separators)
    ASSERT_TRUE(evw::cleanDateSubtitle(QString()).isEmpty());
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("   ")).isEmpty());
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 · 19:00 z")) == QStringLiteral("Dec 19, 2026 · 19:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 19:00 Z")) == QStringLiteral("Dec 19, 2026 19:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("2026-12-19 19:00:00Z")) == QStringLiteral("2026-12-19 19:00:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 · UTC")) == QStringLiteral("Dec 19, 2026"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("  ·  Dec 19, 2026 · · 19:00 GMT  · ")) == QStringLiteral("Dec 19, 2026 · 19:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("— Samedi 19 déc. —")) == QStringLiteral("Samedi 19 déc."));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 · 7:00Z · Istanbul")) == QStringLiteral("Dec 19, 2026 · 7:00 · Istanbul"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19 · 7:30 UTC · Direct")) == QStringLiteral("Dec 19 · 7:30 · Direct"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("9:00z")) == QStringLiteral("9:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Jazz Arena")) == QStringLiteral("Jazz Arena"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Graz")) == QStringLiteral("Graz"));

    // 12. Test normalizeAthleteName
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("  Barbora  Bajčiová ")) == QStringLiteral("barbora bajciova"));
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("Peter Čeleš")) == QStringLiteral("peter celes"));
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("O'Neil-Smith")) == QStringLiteral("oneilsmith"));
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("Levan Saginashvili")) == QStringLiteral("levan saginashvili"));
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("   ")).isEmpty());

    // 13. Test athleteInitials (including quotes and punctuation)
    ASSERT_TRUE(evw::athleteInitials(QString()) == QLatin1String("?"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("   ")) == QLatin1String("?"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("---")) == QLatin1String("?"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("Devon Larratt")) == QLatin1String("DL"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("  Levan   Saginashvili  ")) == QLatin1String("LS"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("John")) == QLatin1String("JO"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("Ermes \"The Gladiator\" Gasparini")) == QLatin1String("EG"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("\"Monster\" Michael Todd")) == QLatin1String("MT"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("\"The Gladiator\" Ermes Gasparini")) == QLatin1String("EG"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("(Devon) Larratt")) == QLatin1String("DL"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("\"Monster\"")) == QLatin1String("MO"));

    // 14. Test formatDivisionWithWeight (deterministic exact + longest match + women super heavyweight)
    ASSERT_TRUE(evw::formatDivisionWithWeight(QString()).isEmpty());
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Heavyweight (115 kg)")) == QStringLiteral("Heavyweight (115 kg)"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Middleweight 210 lb")) == QStringLiteral("Middleweight 210 lb"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Right Arm Super Heavyweight")) == QStringLiteral("Right Arm Super Heavyweight · 115+ kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Super Heavyweight")) == QStringLiteral("Women Super Heavyweight · 80+ kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Left Arm Light Heavyweight")) == QStringLiteral("Left Arm Light Heavyweight · 105 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Right Arm Heavyweight")) == QStringLiteral("Right Arm Heavyweight · 115 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Heavyweight")) == QStringLiteral("Women Heavyweight · 80+ kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Left Arm Middleweight")) == QStringLiteral("Left Arm Middleweight · 95 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Middleweight")) == QStringLiteral("Women Middleweight · 70 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Welterweight")) == QStringLiteral("Welterweight · 85 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Lightweight")) == QStringLiteral("Lightweight · 77 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Lightweight")) == QStringLiteral("Women Lightweight · 60 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Featherweight")) == QStringLiteral("Featherweight · 70 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Open Class")) == QStringLiteral("Open Class"));
    const QHash<QString, QString> customWeights{
        {QStringLiteral("heavyweight"), QStringLiteral("115 kg")},
        {QStringLiteral("super heavyweight"), QStringLiteral("115+ kg")},
        {QStringLiteral("light heavyweight"), QStringLiteral("105 kg")},
        {QStringLiteral("right arm super heavyweight"), QStringLiteral("(115kg+)")},
    };
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Right Arm Super Heavyweight"), customWeights)
                == QStringLiteral("Right Arm Super Heavyweight · (115kg+)"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Super Heavyweight Left"), customWeights)
                == QStringLiteral("Super Heavyweight Left · 115+ kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Light Heavyweight Left"), customWeights)
                == QStringLiteral("Light Heavyweight Left · 105 kg"));

    // 15. Test localizePortalActionLabel
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("WATCH NOW"), QStringLiteral("watch")) == QStringLiteral("Regarder"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("BUY TICKET"), QStringLiteral("buy")) == QStringLiteral("Acheter le PPV"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("SIGN IN"), QStringLiteral("signin")) == QStringLiteral("Se connecter"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Sign up"), QStringLiteral("other")) == QStringLiteral("Créer un compte"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Resume"), QStringLiteral("watch")) == QStringLiteral("Reprendre"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Rewatch"), QStringLiteral("watch")) == QStringLiteral("Regarder le replay"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Read more"), QStringLiteral("other")) == QStringLiteral("Lire plus"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Read less"), QStringLiteral("other")) == QStringLiteral("Lire moins"));

    // 16. Test CacheStore HttpCacheMeta sidecar & touchJson
    {
        QTemporaryDir metaTmp;
        ASSERT_TRUE(metaTmp.isValid());
        evw::CacheStore store(metaTmp.path());
        evw::CacheStore::HttpCacheMeta meta;
        meta.etag = QByteArray("\"abc123\"");
        meta.lastModified = QByteArray("Wed, 21 Oct 2015 07:28:00 GMT");
        store.saveJson(QStringLiteral("etag_test"), QByteArray("{\"ok\":true}"), meta);
        const evw::CacheStore::HttpCacheMeta loaded = store.loadMeta(QStringLiteral("etag_test"));
        ASSERT_TRUE(loaded.etag == meta.etag);
        ASSERT_TRUE(loaded.lastModified == meta.lastModified);
        ASSERT_TRUE(store.touchJson(QStringLiteral("etag_test")));
        store.saveMeta(QStringLiteral("etag_test"), {});
        ASSERT_TRUE(store.loadMeta(QStringLiteral("etag_test")).isEmpty());
    }

    // 17. Test EvwModels matchTierFromText & formatPlaybackTime clamp
    ASSERT_TRUE(evw::matchTierFromText(QStringLiteral("Main Card (Free)")) == evw::MatchTier::Main);
    ASSERT_TRUE(evw::matchTierFromText(QStringLiteral("domain battles")) == evw::MatchTier::Other);
    ASSERT_TRUE(evw::matchTierFromText(QStringLiteral("Free Prelims")) == evw::MatchTier::Prelim);
    ASSERT_TRUE(!evw::formatPlaybackTime(1e30).isEmpty());

    // 18. Test EVW 29 homepage hero HTML + dynamic Avia CSS fixture
    {
        const QString heroHtml = QStringLiteral(R"HTML(
<link rel='stylesheet' href='https://evwsports.com/wp-content/uploads/dynamic_avia/avia_posts_css/post-2009.css?ver=123' />
<div id='av_section_1' class='avia-section av-mxyxfj2j-test home-hero'>
  <h1 class='av-special-heading-tag' itemprop="headline">EVW <strong>29</strong></h1>
  <div class='av-subheading'><p><strong>in Almaty, Kazakhstan, starts in</strong></p></div>
  <div class='av-countdown-timer home-counter'
       data-year=' 2027' data-month='1' data-day=' 27 '
       data-hour='18' data-minute='0' data-timezone='300'></div>
  <a href='https://live.evwsports.com/'><span class='avia_iconbox_title'>Get the PPV</span></a>
  <a href='https://store.evwsports.com/products/evw28-tickets'><span class='avia_iconbox_title'>Get the tickets</span></a>
  <a href='https://evwsports.com/evw28/'><span class='avia_iconbox_title'>Event Details</span></a>
</div>
)HTML");
        const QString heroCss = QStringLiteral(R"CSS(
.avia-section.av-mxyxfj2j-test{
background-image:url(https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg);
}
)CSS");
        const qint64 nowMs = QDateTime(QDate(2026, 12, 27), QTime(21, 0), QTimeZone::UTC).toMSecsSinceEpoch();
        const qint64 expectedUtcMs = QDateTime(QDate(2027, 1, 27), QTime(13, 0), QTimeZone::UTC).toMSecsSinceEpoch();

        ASSERT_TRUE(evw::extractAviaHeroCssUrl(heroHtml).contains(QLatin1String("post-2009.css")));
        ASSERT_TRUE(evw::extractHeroBgFromAviaCss(heroCss, QStringLiteral("av-mxyxfj2j-test")) ==
                    QLatin1String("https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg"));

        const auto hero = evw::parseHomeHeroEvent(heroHtml, heroCss, nowMs);
        ASSERT_TRUE(hero.title == QLatin1String("EVW 29"));
        ASSERT_TRUE(hero.slug == QLatin1String("evw29"));
        ASSERT_TRUE(hero.location == QLatin1String("Almaty, Kazakhstan"));
        ASSERT_TRUE(hero.startTimeUtcMs == expectedUtcMs);
        ASSERT_TRUE(hero.isUpcoming);
        ASSERT_TRUE(hero.bannerUrl == QLatin1String("https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg"));
        ASSERT_TRUE(hero.ppvUrl == QLatin1String("https://live.evwsports.com/"));
        ASSERT_TRUE(hero.ticketsUrl.isEmpty()); // stale evw28 link rejected
        ASSERT_TRUE(hero.link == QLatin1String("https://evwsports.com/")); // stale /evw28/ details rejected

        // Merge into existing WP list (synthetic prepend)
        auto list = evw::parseEventsList(R"JSON([
            {"id":24754,"slug":"evw28","title":{"rendered":"EVW28"},"modified":"2026-11-26","link":"https://evwsports.com/evw28/"},
            {"id":15584,"slug":"kott14","title":{"rendered":"KoTT 14"},"modified":"2026-12-01","link":"https://evwsports.com/kott14/"}
        ])JSON");
        ASSERT_TRUE(list.size() == 2);
        ASSERT_TRUE(list[0].slug == QLatin1String("kott14")); // more recent modifiedIso wins over EVW28
        evw::mergeHeroEventIntoList(list, hero, nowMs);
        ASSERT_TRUE(list.size() == 3);
        ASSERT_TRUE(list[0].slug == QLatin1String("evw29"));
        ASSERT_TRUE(list[0].isUpcoming);
        ASSERT_TRUE(list[0].id == 0);
    }

    // 19. Test broadened parseEventSlug & dateLine with periods
    {
        bool isEvw = false; int num = 0;
        ASSERT_TRUE(evw::parseEventSlug(u"evw-29", isEvw, num) && isEvw && num == 29);
        ASSERT_TRUE(evw::parseEventSlug(u"evw29-event", isEvw, num) && isEvw && num == 29);
        ASSERT_TRUE(evw::parseEventSlug(u"kott14", isEvw, num) && !isEvw && num == 14);
        ASSERT_TRUE(evw::parseEventSlug(u"kott-14-card", isEvw, num) && !isEvw && num == 14);
        ASSERT_TRUE(evw::parseEventSlug(u"kot14-matches", isEvw, num) && !isEvw && num == 14);
        ASSERT_TRUE(!evw::parseEventSlug(u"evw27-prediction-contest", isEvw, num));

        const QByteArray periodDateJson = R"JSON({
            "id": 99, "slug": "evw28", "title": {"rendered": "EVW28"},
            "content": {"rendered": "<p>Live on Dec. 19, 2026.</p>"}
        })JSON";
        const auto d = evw::parseEventDetail(periodDateJson);
        ASSERT_TRUE(d.dateLine == QLatin1String("Live on Dec. 19, 2026"));
    }

    // 20. Test UiFormatters countdown/duration/edge fixes & refresh interval
    {
        const qint64 base = 1700000000000LL;
        ASSERT_TRUE(evw::formatCountdown(base, base) == QLatin1String("EN DIRECT"));
        ASSERT_TRUE(evw::formatCountdown(base + 30000, base) == QStringLiteral("Bient\u00F4t"));
        ASSERT_TRUE(evw::formatCountdown(base + (2 * 3600 + 14 * 60 + 8) * 1000LL, base) == QLatin1String("2h 14m 08s"));
        ASSERT_TRUE(evw::formatCountdown(base + (30 * 86400 + 15 * 3600 + 42 * 60) * 1000LL, base) == QLatin1String("30j 15h 42m"));
        ASSERT_TRUE(evw::formatDurationHms(3661.0) == QLatin1String("1:01:01"));
        ASSERT_TRUE(evw::formatDurationHms(125.0) == QLatin1String("2:05"));
        ASSERT_TRUE(evw::formatDurationHms(-5.0) == QLatin1String("0:00"));
        ASSERT_TRUE(!evw::formatEventLocalDateTime(base).isEmpty());
        ASSERT_TRUE(evw::formatEventLocalDateTime(0).isEmpty());
        ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Open Weight")) == QLatin1String("Open Weight"));
        ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("CW")) == QLatin1String("CW"));
        ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Welterweight")) == QStringLiteral("Women Welterweight \u00B7 65 kg"));
        ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Women Featherweight")) == QStringLiteral("Women Featherweight \u00B7 55 kg"));
        ASSERT_TRUE(evw::detail::endsWithTimeExpr(QStringView(u"12:34"), 5));
        ASSERT_TRUE(!evw::detail::endsWithTimeExpr(QStringView(u"foo12:34"), 8));
        ASSERT_TRUE(evw::frameIntervalMsForRefreshRate(180.0) == 5);
    }

    std::cout << "All EVWLite desktop parser & cache tests passed!\n";
    return 0;
}
