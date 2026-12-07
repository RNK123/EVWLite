#include "ui/LivePortalView.h"
#include "data/EvwRepository.h"
#include "ui/EventNativeWidget.h"
#include "ui/PlayerControlBar.h"
#include "ui/PortalCatalogWidget.h"
#include "ui/UiUtils.h"
#include "web/EvwWebProfile.h"
#include "web/PlayerScripts.h"

#include <QApplication>
#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebEngineCookieStore>
#include <QWebEngineScriptCollection>
#include <QWebEngineView>
#include <algorithm>
#include <cmath>
#include <utility>

namespace evw {

namespace {
PortalCatalog parsePortalCatalogJson(const QJsonObject& catObj, bool defaultLoading) {
    PortalCatalog cat;
    cat.loggedIn = catObj.value(QStringLiteral("loggedIn")).toBool();
    cat.authKnown = catObj.value(QStringLiteral("authKnown")).toBool();
    cat.hasSignInModal = catObj.value(QStringLiteral("hasSignInModal")).toBool();
    cat.loading = catObj.value(QStringLiteral("loading")).toBool(defaultLoading);
    for (const auto& sVal : catObj.value(QStringLiteral("sections")).toArray()) {
        const auto sObj = sVal.toObject();
        PortalSection sec;
        sec.title = sObj.value(QStringLiteral("title")).toString();
        for (const auto& tVal : sObj.value(QStringLiteral("tiles")).toArray()) {
            const auto tObj = tVal.toObject();
            PortalTile tile;
            tile.sectionIdx = tObj.value(QStringLiteral("sectionIdx")).toInt();
            tile.tileIdx = tObj.value(QStringLiteral("tileIdx")).toInt();
            tile.title = tObj.value(QStringLiteral("title")).toString();
            tile.subtitle = tObj.value(QStringLiteral("subtitle")).toString();
            tile.duration = tObj.value(QStringLiteral("duration")).toString();
            tile.thumbnailUrl = tObj.value(QStringLiteral("thumbnailUrl")).toString();
            tile.progress = tObj.value(QStringLiteral("progress")).toDouble();
            sec.tiles.append(std::move(tile));
        }
        cat.sections.append(std::move(sec));
    }
    return cat;
}
QString effectiveCatalogSignature(const PortalCatalog& cat) {
    QString sig;
    sig.reserve(512);
    sig += QString::number(cat.authKnown ? 1 : 0);
    sig += QLatin1Char('|');
    sig += QString::number(cat.loggedIn ? 1 : 0);
    sig += QLatin1Char('|');
    sig += QString::number(cat.loading ? 1 : 0);
    for (const auto& sec : cat.sections) {
        sig += QLatin1String("\nS:");
        sig += sec.title;
        for (const auto& t : sec.tiles) {
            sig += QLatin1String("\nT:");
            sig += t.title;
            sig += QLatin1Char('|');
            sig += t.subtitle;
            sig += QLatin1Char('|');
            sig += t.duration;
            sig += QLatin1Char('|');
            sig += t.thumbnailUrl;
            sig += QLatin1Char('|');
            sig += QString::number(static_cast<int>(std::lround(t.progress * 100.0)));
        }
    }
    return sig;
}
} // namespace

LivePortalView::LivePortalView(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack, 1);

    // 1. Native Catalog
    m_catalogWidget = new PortalCatalogWidget(m_repo, this);
    m_stack->addWidget(m_catalogWidget);

    // 2. Native Event Detail
    m_eventWidget = new EventNativeWidget(m_repo, this);
    m_stack->addWidget(m_eventWidget);

    // 3. Stage (WebView + Floating Native Overlays)
    m_stagePage = new QWidget(this);
    m_stagePage->setObjectName(QStringLiteral("StageRoot"));
    m_stagePage->installEventFilter(this);

    m_webHolder = new QWidget(m_stagePage);
    m_webContainerLayout = new QVBoxLayout(m_webHolder);
    m_webContainerLayout->setContentsMargins(0, 0, 0, 0);
    m_webContainerLayout->setSpacing(0);

    m_stageTopBar = new QWidget(m_stagePage);
    m_stageTopBar->setObjectName(QStringLiteral("StageTopBar"));
    m_stageTopBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* stb = new QHBoxLayout(m_stageTopBar);
    stb->setContentsMargins(20, 14, 20, 20);
    stb->setSpacing(10);

    auto* backBtn = new QPushButton(QStringLiteral("Accueil"), m_stageTopBar);
    backBtn->setObjectName(QStringLiteral("PlayerGlassBtn"));
    backBtn->setIcon(makeVectorIcon(UiIcon::ChevronLeft, QColor(0xFF, 0xFF, 0xFF), 15));
    backBtn->setIconSize(QSize(15, 15));
    backBtn->setFixedHeight(34);
    backBtn->setToolTip(QStringLiteral("Retour à l'accueil"));
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setFocusPolicy(Qt::NoFocus);
    m_stageTitle = new QLabel(QStringLiteral("Lecteur PPV"), m_stageTopBar);
    m_stageTitle->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 900; color: #FFFFFF; background: transparent;"));
    m_liveBadge = makeCompactPill(QStringLiteral("● EN DIRECT"), QStringLiteral("LiveOverlayBadge"), m_stageTopBar, 24);
    m_liveBadge->setVisible(false);

    auto* reloadBtn = new QPushButton(m_stageTopBar);
    reloadBtn->setObjectName(QStringLiteral("PlayerCircleIconBtn"));
    reloadBtn->setFixedSize(34, 34);
    reloadBtn->setIcon(makeVectorIcon(UiIcon::Refresh, QColor(0xFF, 0xFF, 0xFF), 15));
    reloadBtn->setIconSize(QSize(15, 15));
    reloadBtn->setToolTip(QStringLiteral("Recharger le flux"));
    reloadBtn->setCursor(Qt::PointingHandCursor);
    reloadBtn->setFocusPolicy(Qt::NoFocus);
    m_stageFsBtn = new QPushButton(QStringLiteral("Plein écran"), m_stageTopBar);
    m_stageFsBtn->setObjectName(QStringLiteral("PlayerGlassBtn"));
    m_stageFsBtn->setIcon(makeVectorIcon(UiIcon::FullscreenEnter, QColor(0xFF, 0xFF, 0xFF), 14));
    m_stageFsBtn->setIconSize(QSize(14, 14));
    m_stageFsBtn->setFixedHeight(34);
    m_stageFsBtn->setToolTip(QStringLiteral("Basculer en plein écran (F11)"));
    m_stageFsBtn->setCursor(Qt::PointingHandCursor);
    m_stageFsBtn->setFocusPolicy(Qt::NoFocus);

    stb->addWidget(backBtn, 0, Qt::AlignVCenter);
    stb->addSpacing(6);
    stb->addWidget(m_stageTitle, 1, Qt::AlignVCenter);
    stb->addWidget(m_liveBadge, 0, Qt::AlignVCenter);
    stb->addWidget(reloadBtn, 0, Qt::AlignVCenter);
    stb->addWidget(m_stageFsBtn, 0, Qt::AlignVCenter);

    m_playerBar = new PlayerControlBar(m_stagePage);
    m_stack->addWidget(m_stagePage);

    m_controlsHideTimer = new QTimer(this);
    m_controlsHideTimer->setSingleShot(true);
    m_controlsHideTimer->setInterval(2500);
    connect(m_controlsHideTimer, &QTimer::timeout, this, &LivePortalView::hidePlayerControls);

    qApp->installEventFilter(this);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(750);
    connect(m_pollTimer, &QTimer::timeout, this, &LivePortalView::pollBridgeSnapshot);

    // Catalog signals
    connect(m_catalogWidget, &PortalCatalogWidget::tileSelected, this, [this](const PortalTile& tile) {
        ensureInitialized();
        m_playerState = PlayerState{};
        m_dialogState = PortalDialogState{};
        m_lastDialogSignature.clear();
        m_autoPlaySent = false;
        m_playerOnlyApplied = false;
        m_selectedTile = tile;
        m_stageTitle->setText(tile.title);
        MatchTier tier = MatchTier::Other;
        const QVector<Matchup> included = m_catalogWidget->matchesForTile(tile, &tier);
        m_eventWidget->setIncludedMatches(tier, included);
        setMode(Mode::EventNative);
        if (m_pageLoaded) {
            m_hasPendingTile = false;
            dispatchOpenTile(tile);
        } else {
            m_pendingTile = tile;
            m_hasPendingTile = true;
        }
        QTimer::singleShot(60, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_catalogWidget, &PortalCatalogWidget::signInRequested, this, &LivePortalView::startSignIn);
    connect(m_catalogWidget, &PortalCatalogWidget::refreshRequested, this, &LivePortalView::refreshPortal);
    connect(m_catalogWidget, &PortalCatalogWidget::openEventsRequested, this, &LivePortalView::openEventsRequested);

    // EventNative signals
    connect(m_eventWidget, &EventNativeWidget::backRequested, this, &LivePortalView::returnToCatalog);
    connect(m_eventWidget, &EventNativeWidget::signInRequested, this, &LivePortalView::startSignIn);
    connect(m_eventWidget, &EventNativeWidget::actionTriggered, this, [this](const PortalDialogAction& act) {
        if (act.kind == QLatin1String("signin")) {
            startSignIn();
        } else if (act.kind == QLatin1String("buy")) {
            runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.clickDialogAction(%1);").arg(act.index));
            setMode(Mode::PortalWeb);
        } else {
            runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.clickDialogAction(%1);").arg(act.index));
        }
    });

    // Stage & PlayerBar signals
    connect(backBtn, &QPushButton::clicked, this, &LivePortalView::returnToCatalog);
    connect(reloadBtn, &QPushButton::clicked, this, [this]() { if (m_webView) m_webView->reload(); });
    connect(m_stageFsBtn, &QPushButton::clicked, this, &LivePortalView::toggleFullscreen);

    connect(m_playerBar, &PlayerControlBar::playPauseClicked, this, [this]() {
        m_playerState.paused = !m_playerState.paused;
        m_playerBar->updateState(m_playerState);
        if (m_playerState.paused) revealPlayerControls();
        else m_controlsHideTimer->start();
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.playPause();"));
        QTimer::singleShot(80, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_playerBar, &PlayerControlBar::seekToRequested, this, [this](double sec) {
        m_playerState.currentTime = sec;
        m_playerBar->updateState(m_playerState);
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.seekTo(%1);").arg(sec));
        QTimer::singleShot(80, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_playerBar, &PlayerControlBar::seekByRequested, this, [this](double d) {
        m_playerState.currentTime = std::clamp(m_playerState.currentTime + d, 0.0, std::max(0.0, m_playerState.duration));
        m_playerBar->updateState(m_playerState);
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.seekBy(%1);").arg(d));
        QTimer::singleShot(120, this, &LivePortalView::pollBridgeSnapshot);
        QTimer::singleShot(450, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_playerBar, &PlayerControlBar::jumpLiveClicked, this, [this]() { runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.jumpToLive();")); });
    connect(m_playerBar, &PlayerControlBar::toggleMuteClicked, this, [this]() {
        const bool currentlyMuted = m_savedMuted || m_savedVolume <= 0.005;
        if (!currentlyMuted) {
            m_lastNonZeroVolume = std::clamp(m_savedVolume, 0.01, 1.0);
            m_savedMuted = true;
        } else {
            const double restoreVol = (m_lastNonZeroVolume > 0.005) ? m_lastNonZeroVolume : 0.5;
            m_savedMuted = false;
            m_savedVolume = restoreVol;
        }
        m_playerState.muted = m_savedMuted;
        m_playerState.volume = m_savedVolume;
        m_lastUserAudioCmdMs = QDateTime::currentMSecsSinceEpoch();
        m_playerBar->updateState(m_playerState);
        if (m_saveAudioTimer) m_saveAudioTimer->stop();
        saveAudioPrefs();
        applySavedAudioToPlayer();
        QTimer::singleShot(120, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_playerBar, &PlayerControlBar::volumeChanged, this, [this](double v) {
        const double clamped = std::clamp(v, 0.0, 1.0);
        m_savedVolume = clamped;
        if (clamped > 0.005) {
            m_lastNonZeroVolume = clamped;
            m_savedMuted = false;
        } else {
            m_savedMuted = true;
        }
        m_playerState.volume = m_savedVolume;
        m_playerState.muted = m_savedMuted;
        m_lastUserAudioCmdMs = QDateTime::currentMSecsSinceEpoch();
        m_playerBar->updateState(m_playerState);
        if (m_saveAudioTimer) m_saveAudioTimer->start();
        applySavedAudioToPlayer();
    });
    connect(m_playerBar, &PlayerControlBar::rateChanged, this, [this](double r) {
        m_playerState.playbackRate = r;
        m_playerBar->updateState(m_playerState);
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setRate(%1);").arg(r));
    });
    connect(m_playerBar, &PlayerControlBar::fullscreenClicked, this, &LivePortalView::toggleFullscreen);

    if (m_repo) {
        connect(m_repo, &EvwRepository::imageReady, this, [this](const QString& url, const QPixmap& px) {
            m_catalogWidget->updateImage(url, px);
            m_eventWidget->updateImage(url, px);
        });

        // Load cached portal catalog immediately for instant startup
        const QByteArray cachedCat = m_repo->cache().loadJson(QStringLiteral("portal_catalog"), 86400);
        if (!cachedCat.isEmpty()) {
            const auto doc = QJsonDocument::fromJson(cachedCat);
            if (doc.isObject()) {
                m_catalog = parsePortalCatalogJson(doc.object(), false);
                m_catalog.loading = false;
                m_lastCatalogSignature = effectiveCatalogSignature(m_catalog);
                m_catalogWidget->setCatalog(m_catalog);
                QTimer::singleShot(0, this, &LivePortalView::publishAuthState);
            }
        }
    }

    m_saveAudioTimer = new QTimer(this);
    m_saveAudioTimer->setSingleShot(true);
    m_saveAudioTimer->setInterval(250);
    connect(m_saveAudioTimer, &QTimer::timeout, this, &LivePortalView::saveAudioPrefs);

    loadAudioPrefs();
    m_playerState.volume = m_savedVolume;
    m_playerState.muted = m_savedMuted;
    m_playerBar->updateState(m_playerState);

    setMode(Mode::Catalog);
}

LivePortalView::~LivePortalView() {
    if (m_saveAudioTimer && m_saveAudioTimer->isActive()) {
        m_saveAudioTimer->stop();
        saveAudioPrefs();
    }
    if (qApp) qApp->removeEventFilter(this);
    if (m_pollTimer) m_pollTimer->stop();
    if (m_controlsHideTimer) m_controlsHideTimer->stop();
    delete m_webView;
    m_webView = nullptr;
    delete m_profile;
    m_profile = nullptr;
}

void LivePortalView::ensureInitialized() {
    if (m_initialized) return;
    m_initialized = true;

    m_profile = createEvwWebProfile(nullptr);
    m_profile->scripts()->insert(makePlayerEnhancerScript());

    m_webView = new QWebEngineView(m_webHolder);
    auto* page = new EvwWebPage(m_profile, m_webView);
    m_webView->setPage(page);
    m_webView->resize(1280, 720);
    m_webContainerLayout->addWidget(m_webView);
    m_stageTopBar->raise();
    m_playerBar->raise();

    connect(page, &QWebEnginePage::fullScreenRequested, this, &LivePortalView::handleFullScreenRequest);
    connect(page, &EvwWebPage::googleOAuthBlocked, this, [](const QString& currentUrl) {
        openInDedicatedBrowser(currentUrl);
    });
    connect(m_webView, &QWebEngineView::loadStarted, this, [this]() {
        m_pageLoaded = false;
        m_audioAppliedForVideo = false;
    });
    connect(m_webView, &QWebEngineView::loadFinished, this, [this](bool ok) {
        if (!ok) return;
        m_pageLoaded = true;
        if (m_hasPendingTile) {
            const PortalTile tile = m_pendingTile;
            m_hasPendingTile = false;
            dispatchOpenTile(tile);
            QTimer::singleShot(60, this, &LivePortalView::pollBridgeSnapshot);
        }
    });

    m_webView->setUrl(QUrl(QStringLiteral("https://live.evwsports.com/")));
    m_initTimestampMs = QDateTime::currentMSecsSinceEpoch();
    m_pollTimer->setInterval(250);
    m_pollTimer->start();
}

void LivePortalView::setActive(bool active) {
    if (!m_pollTimer) return;
    if (active || m_mode == Mode::Player) {
        if (m_initialized && !m_pollTimer->isActive()) m_pollTimer->start();
    } else {
        m_pollTimer->stop();
    }
}

void LivePortalView::startSignIn() {
    ensureInitialized();
    m_seenLoggedOutInLogin = m_catalog.authKnown && !m_catalog.loggedIn;
    m_loginConfirmCount = 0;
    setMode(Mode::Login);
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.openSignIn();"));
}

void LivePortalView::layoutStageOverlays() {
    if (!m_stagePage || !m_webHolder || !m_stageTopBar || !m_playerBar) return;
    const int w = m_stagePage->width();
    const int h = m_stagePage->height();
    if (w <= 0 || h <= 0) return;

    const int topH = m_stageTopBar->sizeHint().height();
    const int barH = m_playerBar->sizeHint().height();

    if (m_mode == Mode::Player) {
        m_webHolder->setGeometry(0, 0, w, h);
    } else {
        m_webHolder->setGeometry(0, topH, w, std::max(0, h - topH));
    }
    m_stageTopBar->setGeometry(0, 0, w, topH);
    m_playerBar->setGeometry(0, std::max(0, h - barH), w, barH);
    m_stageTopBar->raise();
    m_playerBar->raise();
}

bool LivePortalView::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_stagePage && event->type() == QEvent::Resize) {
        layoutStageOverlays();
    } else if (event->type() == QEvent::KeyPress && isVisible() && isActiveWindow()) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            if (m_mode == Mode::Player && m_isFullscreen) {
                applyFullscreenState(false);
                return true;
            }
            if (m_mode == Mode::EventNative || m_mode == Mode::Login || m_mode == Mode::PortalWeb) {
                returnToCatalog();
                return true;
            }
        }
        if (m_mode == Mode::Player) {
            revealPlayerControls();
        }
    } else if (m_mode == Mode::Player && isVisible() && isActiveWindow()) {
        switch (event->type()) {
            case QEvent::MouseMove:
            case QEvent::MouseButtonPress:
            case QEvent::Wheel:
                revealPlayerControls();
                break;
            default:
                break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void LivePortalView::revealPlayerControls() {
    if (m_mode != Mode::Player || !m_playerState.hasVideo) return;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool needsShow = !m_controlsVisible
        || !m_stageTopBar->isVisible()
        || !m_playerBar->isVisible();
    if (needsShow) {
        m_controlsVisible = true;
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(false);"));
        m_stageTopBar->setVisible(true);
        m_playerBar->setVisible(true);
        layoutStageOverlays();
    }

    if (m_playerState.paused) {
        m_controlsHideTimer->stop();
        m_lastRevealMs = nowMs;
    } else if (needsShow || !m_controlsHideTimer->isActive() || (nowMs - m_lastRevealMs) >= 200) {
        m_lastRevealMs = nowMs;
        m_controlsHideTimer->start();
    }
}

void LivePortalView::hidePlayerControls() {
    if (m_mode != Mode::Player || !m_playerState.hasVideo) return;
    if (m_playerState.paused || m_playerBar->isInteracting() || m_stageTopBar->underMouse()) {
        m_controlsHideTimer->start();
        return;
    }
    m_controlsVisible = false;
    m_stageTopBar->setVisible(false);
    m_playerBar->setVisible(false);
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(true);"));
}

void LivePortalView::setMode(Mode mode) {
    m_mode = mode;
    if (mode == Mode::Catalog) {
        m_playerOnlyApplied = false;
        m_audioAppliedForVideo = false;
        m_controlsHideTimer->stop();
        m_controlsVisible = true;
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(false);"));
        m_stack->setCurrentWidget(m_catalogWidget);
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(false);"));
        m_pollTimer->setInterval(m_catalog.authKnown && !m_catalog.sections.isEmpty() ? 3000 : 1000);
    } else if (mode == Mode::EventNative) {
        m_audioAppliedForVideo = false;
        m_controlsHideTimer->stop();
        m_controlsVisible = true;
        m_stack->setCurrentWidget(m_eventWidget);
        m_eventWidget->setState(m_selectedTile, m_dialogState, m_catalog.loggedIn);
        m_pollTimer->setInterval(120);
    } else {
        m_stack->setCurrentWidget(m_stagePage);
        if (m_webView) m_webView->setFocus();
        const bool isPlayer = (mode == Mode::Player);
        m_stageTopBar->setProperty("playerMode", isPlayer);
        repolishWidget(m_stageTopBar);
        if (m_stageFsBtn) m_stageFsBtn->setVisible(!isPlayer);
        m_controlsVisible = true;
        m_stageTopBar->setVisible(true);
        m_playerBar->setVisible(isPlayer && m_playerState.hasVideo);
        if (mode == Mode::Login) {
            m_playerOnlyApplied = false;
            m_controlsHideTimer->stop();
            m_stageTitle->setText(QStringLiteral("Connexion EVW Sports"));
        } else if (mode == Mode::PortalWeb) {
            m_playerOnlyApplied = false;
            m_controlsHideTimer->stop();
            m_stageTitle->setText(QStringLiteral("Paiement"));
        }
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(false);"));
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(%1);")
                  .arg(isPlayer && m_playerState.hasVideo ? QStringLiteral("true") : QStringLiteral("false")));
        layoutStageOverlays();
        m_pollTimer->setInterval(isPlayer ? 200 : 750);
    }
}

void LivePortalView::pollBridgeSnapshot() {
    if (!m_webView || !m_webView->page()) return;
    QPointer<LivePortalView> self(this);
    const bool playerFastPath = (m_mode == Mode::Player && m_playerState.hasVideo);
    const QString script = playerFastPath
        ? QStringLiteral("window.__evwBridge ? window.__evwBridge.playerSnapshot() : ''")
        : QStringLiteral("window.__evwBridge ? window.__evwBridge.snapshot() : ''");
    m_webView->page()->runJavaScript(script, [this, self, playerFastPath](const QVariant& res) {
        if (!self) return;
        const QString raw = res.toString();
        if (raw.isEmpty()) return;
        const auto doc = QJsonDocument::fromJson(raw.toUtf8());
        if (!doc.isObject()) return;
        const auto root = doc.object();

        if (!playerFastPath) {
            // Catalog
            const auto catObj = root.value(QStringLiteral("catalog")).toObject();
            PortalCatalog cat = parsePortalCatalogJson(catObj, true);

            const qint64 sinceInit = QDateTime::currentMSecsSinceEpoch() - m_initTimestampMs;
            const bool partialHydration = (cat.sections.size() < m_catalog.sections.size()) && (sinceInit < 7000);
            if ((cat.sections.isEmpty() || partialHydration) && !m_catalog.sections.isEmpty()) {
                cat.sections = m_catalog.sections;
                cat.loading = false;
            }
            if (!cat.authKnown) {
                cat.loggedIn = m_catalog.loggedIn;
                cat.authKnown = m_catalog.authKnown;
                m_logoutConfirmCount = 0;
            } else if (m_catalog.loggedIn && !cat.loggedIn) {
                m_logoutConfirmCount++;
                if (m_logoutConfirmCount < 3) {
                    cat.loggedIn = true;
                }
            } else {
                m_logoutConfirmCount = 0;
            }
            const QString sig = effectiveCatalogSignature(cat);
            if (sig != m_lastCatalogSignature) {
                m_lastCatalogSignature = sig;
                if (m_repo && !cat.sections.isEmpty() && !partialHydration) {
                    const QByteArray rawJson = QJsonDocument(catObj).toJson(QJsonDocument::Compact);
                    m_repo->cache().saveJson(QStringLiteral("portal_catalog"), rawJson);
                }
                m_catalog = cat;
                m_catalogWidget->setCatalog(cat);
            }
            publishAuthState();
            if (m_mode == Mode::Catalog && cat.authKnown && (cat.sections.size() >= 2 || sinceInit >= 8000)) {
                if (m_pollTimer->interval() != 3000) m_pollTimer->setInterval(3000);
            }
            if (m_mode == Mode::Login && cat.authKnown && !cat.loggedIn) {
                m_seenLoggedOutInLogin = true;
                m_loginConfirmCount = 0;
            }
            if (m_mode == Mode::Login && m_seenLoggedOutInLogin && cat.authKnown && cat.loggedIn && !cat.hasSignInModal) {
                m_loginConfirmCount++;
                if (m_loginConfirmCount >= 2) {
                    m_seenLoggedOutInLogin = false;
                    m_loginConfirmCount = 0;
                    setMode(Mode::Catalog);
                }
            } else {
                m_loginConfirmCount = 0;
            }

            // Dialog
            const auto dObj = root.value(QStringLiteral("dialog")).toObject();
            const QString dSig = QString::fromUtf8(QJsonDocument(dObj).toJson(QJsonDocument::Compact));
            if (dSig != m_lastDialogSignature) {
                m_lastDialogSignature = dSig;
                PortalDialogState ds;
                ds.open = dObj.value(QStringLiteral("open")).toBool();
                ds.title = dObj.value(QStringLiteral("title")).toString();
                ds.description = dObj.value(QStringLiteral("description")).toString();
                ds.imageUrl = dObj.value(QStringLiteral("imageUrl")).toString();
                for (const auto& aVal : dObj.value(QStringLiteral("actions")).toArray()) {
                    const auto aObj = aVal.toObject();
                    PortalDialogAction act;
                    act.index = aObj.value(QStringLiteral("index")).toInt();
                    act.label = aObj.value(QStringLiteral("label")).toString();
                    act.kind = aObj.value(QStringLiteral("kind")).toString();
                    ds.actions.append(act);
                }
                m_dialogState = std::move(ds);
                if (m_mode == Mode::EventNative) {
                    m_eventWidget->setState(m_selectedTile, m_dialogState, m_catalog.loggedIn);
                }
            }
        }

        // Player
        const auto pObj = playerFastPath ? root : root.value(QStringLiteral("player")).toObject();
        PlayerState st;
        st.hasVideo = pObj.value(QStringLiteral("hasVideo")).toBool();
        st.paused = pObj.value(QStringLiteral("paused")).toBool(true);
        st.buffering = pObj.value(QStringLiteral("buffering")).toBool();
        st.currentTime = pObj.value(QStringLiteral("currentTime")).toDouble();
        st.duration = pObj.value(QStringLiteral("duration")).toDouble();
        st.isLive = pObj.value(QStringLiteral("isLive")).toBool();
        st.muted = pObj.value(QStringLiteral("muted")).toBool();
        st.volume = std::clamp(pObj.value(QStringLiteral("volume")).toDouble(1.0), 0.0, 1.0);
        st.playbackRate = pObj.value(QStringLiteral("playbackRate")).toDouble(1.0);
        st.videoHeight = pObj.value(QStringLiteral("videoHeight")).toInt();
        st.errorMessage = pObj.value(QStringLiteral("errorMessage")).toString();

        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if ((m_mode == Mode::EventNative || m_mode == Mode::Player) && st.hasVideo) {
            if (!m_audioAppliedForVideo) {
                m_audioAppliedForVideo = true;
                m_lastUserAudioCmdMs = nowMs;
                applySavedAudioToPlayer();
                const qint64 applyStamp = nowMs;
                QTimer::singleShot(450, this, [this, applyStamp]() {
                    if (m_mode == Mode::Player && m_playerState.hasVideo && m_lastUserAudioCmdMs == applyStamp) {
                        applySavedAudioToPlayer();
                    }
                });
            }
            const bool inAudioGrace = (nowMs - m_lastUserAudioCmdMs) < 500;
            if (inAudioGrace) {
                st.muted = m_savedMuted;
                st.volume = m_savedVolume;
            } else {
                const bool jsAudioChanged =
                    (st.muted != m_savedMuted) ||
                    (static_cast<int>(std::lround(st.volume * 100.0)) != static_cast<int>(std::lround(m_savedVolume * 100.0)));
                if (jsAudioChanged) {
                    m_savedMuted = st.muted;
                    if (st.volume > 0.005) {
                        m_savedVolume = st.volume;
                        m_lastNonZeroVolume = st.volume;
                    } else if (!st.muted) {
                        m_savedVolume = 0.0;
                    }
                    if (m_saveAudioTimer) m_saveAudioTimer->start();
                }
            }
        } else {
            st.muted = m_savedMuted;
            st.volume = m_savedVolume;
        }

        const bool wasPaused = m_playerState.paused;
        const bool stateChanged =
            m_playerState.hasVideo != st.hasVideo ||
            m_playerState.paused != st.paused ||
            m_playerState.buffering != st.buffering ||
            static_cast<int>(m_playerState.currentTime * 4.0) != static_cast<int>(st.currentTime * 4.0) ||
            static_cast<int>(m_playerState.duration) != static_cast<int>(st.duration) ||
            m_playerState.isLive != st.isLive ||
            m_playerState.muted != st.muted ||
            static_cast<int>(m_playerState.volume * 100.0) != static_cast<int>(st.volume * 100.0) ||
            static_cast<int>(m_playerState.playbackRate * 100.0) != static_cast<int>(st.playbackRate * 100.0) ||
            m_playerState.videoHeight != st.videoHeight ||
            m_playerState.errorMessage != st.errorMessage;
        m_playerState = st;

        const qint64 jsActivity = static_cast<qint64>(pObj.value(QStringLiteral("lastActivityMs")).toDouble());
        if (jsActivity > m_lastJsActivityMs) {
            m_lastJsActivityMs = jsActivity;
            if (m_mode == Mode::Player && st.hasVideo) {
                revealPlayerControls();
            }
        }

        if ((m_mode == Mode::EventNative || m_mode == Mode::Player) && st.hasVideo) {
            if (!m_playerOnlyApplied) {
                m_playerOnlyApplied = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(true);"));
            }
            if (!m_autoPlaySent) {
                m_autoPlaySent = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.ensurePlaying();"));
            }
            if (m_mode == Mode::EventNative) {
                setMode(Mode::Player);
                revealPlayerControls();
            } else if (wasPaused != st.paused) {
                if (st.paused) {
                    revealPlayerControls();
                } else {
                    m_controlsHideTimer->start();
                }
            }
            if (stateChanged) {
                m_liveBadge->setVisible(st.isLive);
                m_playerBar->updateState(st);
                if (m_playerBar->height() != m_playerBar->sizeHint().height()) {
                    layoutStageOverlays();
                }
            }
        } else if (m_mode == Mode::Player) {
            m_audioAppliedForVideo = false;
            if (m_playerOnlyApplied) {
                m_playerOnlyApplied = false;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(false);"));
            }
            if (!m_controlsVisible) {
                m_controlsVisible = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(false);"));
            }
            m_controlsHideTimer->stop();
            m_stageTopBar->setVisible(true);
            m_liveBadge->setVisible(false);
            m_playerBar->setVisible(false);
        }
    });
}

void LivePortalView::applyFullscreenState(bool enter) {
    m_isFullscreen = enter;
    m_playerBar->setFullscreenState(m_isFullscreen);
    if (m_stageFsBtn) {
        m_stageFsBtn->setText(m_isFullscreen ? QStringLiteral("Quitter plein écran") : QStringLiteral("Plein écran"));
        m_stageFsBtn->setIcon(makeVectorIcon(
            m_isFullscreen ? UiIcon::FullscreenExit : UiIcon::FullscreenEnter,
            QColor(0xFF, 0xFF, 0xFF), 14));
        m_stageFsBtn->setToolTip(m_isFullscreen
            ? QStringLiteral("Quitter le plein écran (F11 / Échap)")
            : QStringLiteral("Basculer en plein écran (F11)"));
    }
    emit fullscreenRequested(m_isFullscreen);
    if (m_mode == Mode::Player && m_playerState.hasVideo) {
        revealPlayerControls();
    } else {
        m_stageTopBar->setVisible(!m_isFullscreen);
        layoutStageOverlays();
    }
}

void LivePortalView::toggleFullscreen() {
    applyFullscreenState(!m_isFullscreen);
}

void LivePortalView::exitFullscreenIfActive() {
    if (m_isFullscreen) {
        applyFullscreenState(false);
    }
}

void LivePortalView::handleFullScreenRequest(QWebEngineFullScreenRequest request) {
    request.accept();
    applyFullscreenState(request.toggleOn());
}

void LivePortalView::loadAudioPrefs() {
    QSettings settings;
    const double vol = settings.value(QStringLiteral("player/volume"), 1.0).toDouble();
    m_savedVolume = std::clamp(std::isfinite(vol) ? vol : 1.0, 0.0, 1.0);
    const double fallbackLast = (m_savedVolume > 0.005) ? m_savedVolume : 1.0;
    const double lastNz = settings.value(QStringLiteral("player/lastNonZeroVolume"), fallbackLast).toDouble();
    m_lastNonZeroVolume = std::clamp(std::isfinite(lastNz) && lastNz > 0.005 ? lastNz : fallbackLast, 0.01, 1.0);
    m_savedMuted = settings.value(QStringLiteral("player/muted"), false).toBool() || m_savedVolume <= 0.005;
}

void LivePortalView::saveAudioPrefs() {
    QSettings settings;
    settings.setValue(QStringLiteral("player/volume"), m_savedVolume);
    settings.setValue(QStringLiteral("player/lastNonZeroVolume"), m_lastNonZeroVolume);
    settings.setValue(QStringLiteral("player/muted"), m_savedMuted);
}

void LivePortalView::applySavedAudioToPlayer() {
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.applyAudioState(%1, %2, %3);")
              .arg(m_savedVolume, 0, 'f', 4)
              .arg(m_savedMuted ? QStringLiteral("true") : QStringLiteral("false"))
              .arg(m_lastNonZeroVolume, 0, 'f', 4));
}

void LivePortalView::runJs(const QString& js) {
    if (m_webView && m_webView->page()) {
        m_webView->page()->runJavaScript(js);
    }
}

void LivePortalView::dispatchOpenTile(const PortalTile& tile) {
    const QString quotedTitle = QString::fromUtf8(
        QJsonDocument(QJsonArray{tile.title}).toJson(QJsonDocument::Compact)).mid(1);
    const QString jsTitle = quotedTitle.left(quotedTitle.size() - 1);
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.openTile(%1, %2, %3);")
              .arg(tile.sectionIdx).arg(tile.tileIdx).arg(jsTitle));
}

void LivePortalView::publishAuthState() {
    const int code = (m_catalog.authKnown ? 2 : 0) | (m_catalog.loggedIn ? 1 : 0);
    if (code == m_lastAuthPublished) return;
    m_lastAuthPublished = code;
    emit authStateChanged(m_catalog.authKnown, m_catalog.loggedIn);
}

void LivePortalView::returnToCatalog() {
    m_hasPendingTile = false;
    m_playerState = PlayerState{};
    m_dialogState = PortalDialogState{};
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.goHome();"));
    setMode(Mode::Catalog);
}

void LivePortalView::setCatalogSearch(const QString& query) {
    m_catalogWidget->setSearchQuery(query);
    if (!query.trimmed().isEmpty() && m_mode == Mode::EventNative) {
        returnToCatalog();
    }
}

void LivePortalView::refreshPortal() {
    ensureInitialized();
    m_hasPendingTile = false;
    if (m_mode == Mode::Catalog && m_webView) m_webView->setUrl(QUrl(QStringLiteral("https://live.evwsports.com/")));
}

void LivePortalView::clearCache() {
    ensureInitialized();
    if (m_profile) m_profile->clearHttpCache();
}

void LivePortalView::signOut() {
    ensureInitialized();
    if (!m_profile) return;
    m_hasPendingTile = false;
    m_logoutConfirmCount = 0;
    m_catalog.loggedIn = false;
    m_lastCatalogSignature = effectiveCatalogSignature(m_catalog);
    m_catalogWidget->setCatalog(m_catalog);
    publishAuthState();
    m_profile->cookieStore()->deleteAllCookies();
    m_profile->clearHttpCache();
    if (m_webView) m_webView->setUrl(QUrl(QStringLiteral("https://live.evwsports.com/")));
    setMode(Mode::Catalog);
}

} // namespace evw
