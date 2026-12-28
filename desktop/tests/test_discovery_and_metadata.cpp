#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QSharedPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QTimeZone>
#include <iostream>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "data/EvwParsers.h"
#include "data/EvwRepository.h"
#include "data/MatchMetadata.h"
#include "model/EvwModels.h"

using namespace evw;

void testRomanNumeralsAndBroadSlugs() {
    bool isEvw = false;
    int num = 0;
    
    auto assertSlug = [&](QStringView slug, bool expectedIsEvw, bool expectedValid, int expectedNum) {
        bool result = parseEventTitleOrSlug(slug, isEvw, num);
        if (result != expectedValid || (result && (isEvw != expectedIsEvw || num != expectedNum))) {
            std::cerr << "Failed slug test: " << slug.toUtf8().constData() << std::endl;
            std::exit(1);
        }
    };

    assertSlug(u"evw-29", true, true, 29);
    assertSlug(u"east-vs-west-29", true, true, 29);
    assertSlug(u"East vs West XXIX", true, true, 29);
    assertSlug(u"east-vs-west-xviii", true, true, 18);
    assertSlug(u"kott-14", false, true, 14);
    assertSlug(u"King of the Table XIV", false, true, 14);
    assertSlug(u"about-us", false, false, 0);
    assertSlug(u"evw27-prediction-contest", false, false, 0);
    std::cout << "testRomanNumeralsAndBroadSlugs passed!" << std::endl;
}

void testMasonryCaptionsAndFilenameMetadata() {
    QByteArray wpJson = R"({
        "id": 280,
        "slug": "evw28",
        "title": {"rendered": "East vs West 28"},
        "content": {
            "rendered": "<div><a class='av-masonry-entry' title='Levan Saginashvili vs Devon Larratt'><img src='https://evwsports.com/wp-content/uploads/evw28_01_Levan_vs_Devon_SHW_RH.jpg'/><div class='av-masonry-entry-content'>Right Arm · Super Heavyweight World Title</div></a><a class='av-masonry-entry' title='Ermes Gasparini vs Vitaly Laletin'><img src='https://evwsports.com/wp-content/uploads/evw28_02_Ermes_vs_Vitaly_LH_115kg.jpg'/></a></div>"
        }
    })";
    
    EventDetail detail = parseEventDetail(wpJson);
    if (detail.matchups.size() != 2) {
        std::cerr << "FAIL masonry count: " << detail.matchups.size() << "\n";
        std::exit(1);
    }
    
    auto& mu1 = detail.matchups[0];
    if (!mu1.caption.contains("Right Arm") || mu1.arm != "Right" || mu1.weightClass.isEmpty() || mu1.stakes.isEmpty() || mu1.boutNumber != 1 || mu1.athleteA != "Levan Saginashvili" || mu1.athleteB != "Devon Larratt") {
        std::cerr << "FAIL mu1: cap=" << mu1.caption.toStdString() << " arm=" << mu1.arm.toStdString()
                  << " wc=" << mu1.weightClass.toStdString() << " stakes=" << mu1.stakes.toStdString()
                  << " bout=" << mu1.boutNumber << " A=" << mu1.athleteA.toStdString() << " B=" << mu1.athleteB.toStdString() << "\n";
        std::exit(1);
    }
    
    auto& mu2 = detail.matchups[1];
    if (mu2.arm != "Left" || mu2.boutNumber != 2 || mu2.athleteA != "Ermes Gasparini" || mu2.athleteB != "Vitaly Laletin") {
        std::cerr << "FAIL mu2: arm=" << mu2.arm.toStdString() << " bout=" << mu2.boutNumber
                  << " A=" << mu2.athleteA.toStdString() << " B=" << mu2.athleteB.toStdString() << "\n";
        std::exit(1);
    }
    
    std::cout << "testMasonryCaptionsAndFilenameMetadata passed!" << std::endl;
}

void testNonNumberedFutureCountdownHero() {
    QString html = R"(<div id="av_section_1" class="avia-section avia-section-1"><h1>East vs West Istanbul</h1><div class="av-countdown-timer" data-year="2028" data-month="6" data-day="15" data-hour="18" data-minute="0" data-timezone="+00:00"></div></div>)";
    qint64 nowUtcMs = QDateTime(QDate(2026, 12, 1), QTime(0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    
    EventSummary hero = parseHomeHeroEvent(html, {}, nowUtcMs);
    
    if (!hero.isUpcoming || hero.startTimeUtcMs <= nowUtcMs || hero.slug.isEmpty() || !hero.title.contains("Istanbul")) {
        std::cerr << "FAIL hero: upcoming=" << hero.isUpcoming << " start=" << hero.startTimeUtcMs
                  << " slug=" << hero.slug.toStdString() << " title=" << hero.title.toStdString() << "\n";
        std::exit(1);
    }
    std::cout << "testNonNumberedFutureCountdownHero passed!" << std::endl;
}

void testTribeEventsAndCombineDiscovered() {
    QByteArray tribeJson = R"({"events":[{"id":4242,"slug":"east-vs-west-30","title":"East vs West 30","start_date_utc":"2028-09-01 18:00:00","url":"https://evwsports.com/event/east-vs-west-30/","venue":{"venue":"Green Park","city":"Istanbul","country":"Turkey"},"image":{"url":"https://evwsports.com/wp-content/uploads/evw30.jpg"}}]})";
    qint64 nowUtcMs = QDateTime(QDate(2026, 12, 1), QTime(0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    
    QVector<EventSummary> tribeEvents = parseTribeEventsJson(tribeJson, nowUtcMs);
    if (tribeEvents.size() != 1 || !tribeEvents[0].isUpcoming || tribeEvents[0].startTimeUtcMs <= nowUtcMs) {
        std::cerr << "FAIL tribe parse: size=" << tribeEvents.size() << "\n";
        std::exit(1);
    }
    
    QVector<EventSummary> wpEvents = { {280, "evw-28", "East vs West 28", 0, "Istanbul", "", "", "", "", 0, false, ""} };
    EventSummary hero = { 0, "evw-29", "East vs West 29", 0, "Istanbul", "", "", "", "", QDateTime(QDate(2028, 5, 1), QTime(18, 0), QTimeZone::UTC).toMSecsSinceEpoch(), true, "" };
    
    QVector<EventSummary> combined = EvwRepository::combineDiscoveredEvents(wpEvents, hero, tribeEvents, nowUtcMs);
    
    if (combined.size() != 3) std::exit(1);
    bool foundId0 = false, foundNegative = false, found280 = false;
    for (const auto& e : combined) {
        if (e.id == 0) foundId0 = true;
        if (e.id < 0) foundNegative = true;
        if (e.id == 280) found280 = true;
    }
    if (!foundId0 || !foundNegative || !found280) std::exit(1);
    std::cout << "testTribeEventsAndCombineDiscovered passed!" << std::endl;
}

void testMatchMetadataCrossRefAndFormatters() {
    RankingDivision div;
    div.title = "Right Arm Super Heavyweight";
    div.weightSubtitle = "+115 kg";
    div.arm = "Right";
    div.champion = {1, "Levan Saginashvili", "GEO", "", ""};
    div.athletes = { {1, "Devon Larratt", "CAN", "url1", ""}, {2, "Peter Čeleš", "SVK", "url2", ""} };
    
    ResultEvent re1;
    re1.title = "EVW 1";
    re1.matches = { {"Devon \"No Limits\" Larratt", "3-2", "Peter Celes", "Right Arm Super Heavyweight"} };
    
    ResultEvent re2;
    re2.title = "EVW 2";
    re2.matches = { {"Peter Čeleš", "3-1", "Devon Larratt", "Right Arm Super Heavyweight World Title"} };
    
    MatchCrossRefContext ctx;
    ctx.rankings = {div};
    ctx.evwResults = {re1, re2};
    ctx.athleteMedia = {{"devon larratt", "photo_devon"}, {"peter celes", "photo_peter"}};
    ctx.divisionWeights = buildDivisionWeightsMap(ctx.rankings);
    
    if (!athletesMatchFuzzy(QStringLiteral("Peter Čeleš"), QStringLiteral("Peter Celes"))) std::exit(1);
    
    Matchup mu;
    mu.title = "Devon Larratt vs Peter Čeleš";
    mu.caption = "Right Arm · Super Heavyweight · World Title";
    
    ResolvedMatchMetadata res = resolveMatchMetadata(mu, "EVW 3", "2025", ctx);
    if (res.athleteA.bestRank != 1 || res.athleteB.bestRank != 2 || res.athleteA.country != "CAN" || res.athleteB.country != "SVK" || res.athleteA.photoUrl.isEmpty() || res.headToHead.size() != 2 || res.winsA != 1 || res.winsB != 1) std::exit(1);
    
    ResolvedMatchMetadata res2 = resolveResultMatchMetadata(re2, re2.matches[0], ctx);
    if (!res2.hasResult || res2.athleteA.displayName != "Devon Larratt" || res2.athleteB.displayName != "Peter Čeleš" || res2.headToHead.size() != 2) std::exit(1);
    
    // weightDisplayFr strips double parentheses
    {
        ResolvedMatchMetadata w1;
        w1.weightClass = QStringLiteral("Heavyweight");
        w1.weightLimit = QStringLiteral("(105kg / 232lb)");
        if (w1.weightDisplayFr() != QStringLiteral("Heavyweight (105kg / 232lb)")) std::exit(1);

        ResolvedMatchMetadata w2;
        w2.weightClass = QStringLiteral("Super Heavyweight");
        w2.weightLimit = QStringLiteral("(115kg / 254lb) PLUS");
        if (w2.weightDisplayFr() != QStringLiteral("Super Heavyweight (115kg / 254lb+)")) std::exit(1);

        ResolvedMatchMetadata w3;
        w3.weightClass = QStringLiteral("Heavyweight");
        w3.weightLimit = QStringLiteral("105kg");
        if (w3.weightDisplayFr() != QStringLiteral("Heavyweight (105kg)")) std::exit(1);
    }

    std::cout << "testMatchMetadataCrossRefAndFormatters passed!" << std::endl;
}

void testRepositoryHttp304AndMultiPageDiscovery() {
    QTemporaryDir tmp1;
    qputenv("XDG_CACHE_HOME", tmp1.path().toUtf8());
    
    int page2Hits = 0, page3Hits = 0;
    QTcpServer server;
    server.listen(QHostAddress::LocalHost, 0);
    
    auto setupServer = [&](QTcpServer* srv) {
        QObject::connect(srv, &QTcpServer::newConnection, srv, [srv, &page2Hits, &page3Hits]() {
            QTcpSocket* socket = srv->nextPendingConnection();
            auto buf = QSharedPointer<QByteArray>::create();
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, buf, &page2Hits, &page3Hits]() {
                buf->append(socket->readAll());
                if (buf->contains("\r\n\r\n")) {
                    const QString requestStr = QString::fromUtf8(*buf);
                    auto httpResp = [](const QByteArray& statusLine, const QByteArray& extraHeaders, const QByteArray& body) {
                        return statusLine + "\r\n" + extraHeaders
                            + "Content-Length: " + QByteArray::number(body.size())
                            + "\r\nConnection: close\r\n\r\n" + body;
                    };
                    QByteArray resp;
                    if (requestStr.startsWith(QLatin1String("GET /wp-json/wp/v2/pages")) && requestStr.contains(QLatin1String("page=2"))) {
                        page2Hits++;
                        const QByteArray body = R"([{"id":270,"slug":"evw27","title":{"rendered":"East vs West 27"},"modified":"2026-08-01T12:00:00","link":"https://evwsports.com/evw27/"}])";
                        resp = httpResp("HTTP/1.1 200 OK", "Content-Type: application/json\r\n", body);
                    } else if (requestStr.startsWith(QLatin1String("GET /wp-json/wp/v2/pages")) && requestStr.contains(QLatin1String("page=3"))) {
                        page3Hits++;
                        const QByteArray body = R"([{"id":260,"slug":"evw26","title":{"rendered":"East vs West 26"},"modified":"2026-06-01T12:00:00","link":"https://evwsports.com/evw26/"}])";
                        resp = httpResp("HTTP/1.1 200 OK", "Content-Type: application/json\r\n", body);
                    } else if (requestStr.startsWith(QLatin1String("GET /wp-json/wp/v2/pages"))) {
                        const QByteArray body = R"([{"id":280,"slug":"evw28","title":{"rendered":"East vs West 28"},"modified":"2026-10-01T12:00:00","link":"https://evwsports.com/evw28/"}])";
                        resp = httpResp("HTTP/1.1 200 OK", "Content-Type: application/json\r\nX-WP-TotalPages: 3\r\nETag: \"wp-p1\"\r\n", body);
                    } else if (requestStr.startsWith(QLatin1String("GET /home"))) {
                        const QByteArray body = R"(<div id="av_section_1" class="avia-section"><h1>East vs West 29</h1><div class="av-countdown-timer" data-year="2028" data-month="5" data-day="1" data-hour="18" data-minute="0" data-timezone="+00:00"></div></div>)";
                        resp = httpResp("HTTP/1.1 200 OK", "Content-Type: text/html\r\n", body);
                    } else if (requestStr.startsWith(QLatin1String("GET /tribe"))) {
                        const QByteArray body = R"({"events":[{"id":4242,"slug":"east-vs-west-30","title":"East vs West 30","start_date_utc":"2028-09-01 18:00:00","url":"https://evwsports.com/event/east-vs-west-30/"}]})";
                        resp = httpResp("HTTP/1.1 200 OK", "Content-Type: application/json\r\n", body);
                    } else {
                        resp = httpResp("HTTP/1.1 404 Not Found", "", "");
                    }
                    socket->write(resp);
                    socket->flush();
                    socket->disconnectFromHost();
                    socket->deleteLater();
                }
            });
        });
    };
    setupServer(&server);
    
    const QString base1 = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
    EvwRepository repo;
    repo.setEndpointsForTesting(base1 + QStringLiteral("/wp-json/wp/v2"),
                                base1 + QStringLiteral("/home"),
                                base1 + QStringLiteral("/tribe"));
    
    QVector<EventSummary> latest1;
    QEventLoop loop;
    auto hasAll5 = [](const QVector<EventSummary>& evs) {
        auto hasSlug = [&](QLatin1String s) {
            for (const auto& e : evs) if (e.slug == s) return true;
            return false;
        };
        return hasSlug(QLatin1String("evw28")) && hasSlug(QLatin1String("evw27"))
            && hasSlug(QLatin1String("evw26")) && hasSlug(QLatin1String("evw29"))
            && hasSlug(QLatin1String("east-vs-west-30"));
    };
    QObject::connect(&repo, &EvwRepository::eventsListReady, &loop, [&](const QVector<EventSummary>& evs, bool) {
        latest1 = evs;
        if (hasAll5(evs)) loop.quit();
    });
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    repo.fetchEventsList(true);
    loop.exec();
    
    if (page2Hits < 1 || page3Hits < 1 || !hasAll5(latest1)) {
        std::cerr << "FAIL Part A multi-page: p2=" << page2Hits << " p3=" << page3Hits << " count=" << latest1.size() << "\n";
        std::exit(1);
    }
    
    // Part B: HTTP 304 immunity on WP pages!
    // Pre-populate stale events_list_v2 with ONLY evw28 + ETag, NO home_hero_html cached.
    QTemporaryDir tmp2;
    qputenv("XDG_CACHE_HOME", tmp2.path().toUtf8());
    EvwRepository repo2;
    const QByteArray staleWpJson = R"([{"id":280,"slug":"evw28","title":{"rendered":"East vs West 28"},"modified":"2026-10-01T12:00:00","link":"https://evwsports.com/evw28/"}])";
    repo2.cache().saveJson(QStringLiteral("events_list_v2"), staleWpJson, CacheStore::HttpCacheMeta{"\"wp-etag-1\"", {}});
    
    QDirIterator it(tmp2.path(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile f(it.next());
        if (f.open(QIODevice::ReadWrite)) {
            f.setFileTime(QDateTime::currentDateTimeUtc().addSecs(-3600), QFile::FileModificationTime);
            f.close();
        }
    }
    
    int wp304Hits = 0, homeHits = 0, tribe404Hits = 0, errorCount = 0;
    QTcpServer server2;
    server2.listen(QHostAddress::LocalHost, 0);
    
    QObject::connect(&server2, &QTcpServer::newConnection, &server2, [&]() {
        QTcpSocket* s = server2.nextPendingConnection();
        auto buf = QSharedPointer<QByteArray>::create();
        auto replied = QSharedPointer<bool>::create(false);
        QObject::connect(s, &QTcpSocket::readyRead, s, [s, buf, replied, &wp304Hits, &homeHits, &tribe404Hits]() {
            if (*replied) return;
            buf->append(s->readAll());
            if (!buf->contains("\r\n\r\n")) return;
            *replied = true;
            const QString req = QString::fromUtf8(*buf);
            QByteArray resp;
            if (req.startsWith(QLatin1String("GET /wp-json/wp/v2/pages")) && req.contains(QLatin1String("If-None-Match"), Qt::CaseInsensitive)) {
                wp304Hits++;
                resp = "HTTP/1.1 304 Not Modified\r\nETag: \"wp-etag-1\"\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            } else if (req.startsWith(QLatin1String("GET /home"))) {
                homeHits++;
                const QByteArray body = R"(<div id="av_section_1" class="avia-section"><h1>East vs West 29</h1><div class="av-countdown-timer" data-year="2028" data-month="5" data-day="1" data-hour="18" data-minute="0" data-timezone="+00:00"></div></div>)";
                resp = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
            } else if (req.startsWith(QLatin1String("GET /tribe"))) {
                tribe404Hits++;
                resp = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            } else {
                resp = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            }
            s->write(resp);
            s->flush();
            s->disconnectFromHost();
            s->deleteLater();
        });
    });
    
    const QString base2 = QStringLiteral("http://127.0.0.1:%1").arg(server2.serverPort());
    repo2.setEndpointsForTesting(base2 + QStringLiteral("/wp-json/wp/v2"),
                                 base2 + QStringLiteral("/home"),
                                 base2 + QStringLiteral("/tribe"));
    QObject::connect(&repo2, &EvwRepository::errorOccurred, &repo2, [&](const QString& ctx, const QString& msg) {
        std::cerr << "Unexpected errorOccurred: " << ctx.toStdString() << " - " << msg.toStdString() << "\n";
        errorCount++;
    });
    
    QVector<EventSummary> latest2;
    auto hasEvw28AndEvw29 = [](const QVector<EventSummary>& evs) {
        bool has28 = false, has29 = false;
        for (const auto& e : evs) {
            if (e.slug == QLatin1String("evw28") && e.id == 280) has28 = true;
            if (e.slug == QLatin1String("evw29") && e.id == 0 && e.isUpcoming) has29 = true;
        }
        return has28 && has29;
    };
    QEventLoop loop2;
    QObject::connect(&repo2, &EvwRepository::eventsListReady, &loop2, [&](const QVector<EventSummary>& evs, bool) {
        latest2 = evs;
        if (hasEvw28AndEvw29(evs) && wp304Hits >= 1 && homeHits >= 1) loop2.quit();
    });
    QTimer::singleShot(5000, &loop2, &QEventLoop::quit);
    repo2.fetchEventsList(false);
    loop2.exec();
    
    if (wp304Hits < 1 || homeHits < 1 || !hasEvw28AndEvw29(latest2) || errorCount > 0) {
        std::cerr << "FAIL Part B 304: wp304=" << wp304Hits << " home=" << homeHits
                  << " tribe404=" << tribe404Hits << " err=" << errorCount << " count=" << latest2.size() << "\n";
        std::exit(1);
    }
    std::cout << "testRepositoryHttp304AndMultiPageDiscovery passed!" << std::endl;
}

static void testMergeHeroLinkAndDetailGuard() {
    const qint64 now = 1800000000000LL;
    EventSummary wp29, hero29, oldWp, pastHero;
    wp29.id = 29000; wp29.slug = QStringLiteral("evw29"); wp29.title = QStringLiteral("EVW29");
    wp29.link = QStringLiteral("https://evwsports.com/evw29/"); wp29.modifiedIso = QStringLiteral("2027-01-10T12:00:00"); wp29.sortOrder = 59;
    hero29.slug = QStringLiteral("evw29"); hero29.title = QStringLiteral("EVW 29");
    hero29.link = QStringLiteral("https://evwsports.com/"); hero29.startTimeUtcMs = now + 86400000LL; hero29.isUpcoming = true;
    QVector<EventSummary> list{wp29};
    mergeHeroEventIntoList(list, hero29, now);
    if (list.size() != 1 || list.first().link != QLatin1String("https://evwsports.com/evw29/")) std::exit(1);

    oldWp.id = 100; oldWp.slug = QStringLiteral("evw5-matches"); oldWp.modifiedIso = QStringLiteral("2023-06-07T00:00:00"); oldWp.sortOrder = 11;
    pastHero.slug = QStringLiteral("evw29"); pastHero.startTimeUtcMs = now - 3600000LL; pastHero.sortOrder = 59;
    QVector<EventSummary> sorted{oldWp, pastHero};
    sortEventsList(sorted);
    if (sorted.first().slug != QLatin1String("evw29")) std::exit(1);

    EvwRepository repo;
    int errCount = 0;
    QObject::connect(&repo, &EvwRepository::errorOccurred, &repo, [&](const QString&, const QString&) { ++errCount; });
    repo.fetchEventDetail(0, true);
    repo.fetchEventDetail(-100001, true);
    QCoreApplication::processEvents();
    if (errCount != 0) std::exit(1);
    std::cout << "testMergeHeroLinkAndDetailGuard passed!" << std::endl;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    testRomanNumeralsAndBroadSlugs();
    testMasonryCaptionsAndFilenameMetadata();
    testNonNumberedFutureCountdownHero();
    testTribeEventsAndCombineDiscovered();
    testMatchMetadataCrossRefAndFormatters();
    testRepositoryHttp304AndMultiPageDiscovery();
    testMergeHeroLinkAndDetailGuard();
    std::cout << "All EVWLite discovery, metadata & HTTP 304 tests passed!" << std::endl;
    return 0;
}
