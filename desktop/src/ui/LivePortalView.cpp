#include "ui/LivePortalView.h"
#include "data/EvwRepository.h"
#include "ui/EventNativeWidget.h"
#include "ui/Motion.h"
#include "ui/PlayerControlBar.h"
#include "ui/PortalBridgeHelpers.h"
#include "ui/PortalCatalogWidget.h"
#include "ui/UiUtils.h"
#include "web/EvwWebProfile.h"
#include "web/PlayerScripts.h"

#include <QApplication>
#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QMetaObject>
#include <QPointer>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebEngineScriptCollection>
#include <QWebEngineView>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace evw {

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
    m_stageTitle->setObjectName(QStringLiteral("StageTopTitle"));
    m_liveBadge = new motion::LivePulseBadge(m_stageTopBar);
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

    auto* escShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escShortcut, &QShortcut::activated, this, [this]() {
        if (m_mode == Mode::Player && m_isFullscreen) {
            applyFullscreenState(false);
        } else if (m_mode == Mode::EventNative || m_mode == Mode::Login || m_mode == Mode::PortalWeb) {
            returnToCatalog();
        }
    });

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(750);
    connect(m_pollTimer, &QTimer::timeout, this, &LivePortalView::pollBridgeSnapshot);

    // Catalog signals
    connect(m_catalogWidget, &PortalCatalogWidget::tileSelected, this, [this](const PortalTile& tile) {
        ensureInitialized();
        m_playerState = PlayerState{};
        m_dialogState = PortalDialogState{};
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
    connect(m_playerBar, &PlayerControlBar::jumpLiveClicked, this, [this]() {
        runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.jumpToLive();"));
        QTimer::singleShot(120, this, &LivePortalView::pollBridgeSnapshot);
    });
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
        QTimer::singleShot(120, this, &LivePortalView::pollBridgeSnapshot);
    });
    connect(m_playerBar, &PlayerControlBar::fullscreenClicked, this, &LivePortalView::toggleFullscreen);

    if (m_repo) {
        connect(m_repo, &EvwRepository::imageReady, this, [this](const QString& url, const QPixmap& px) {
            m_catalogWidget->updateImage(url, px);
            m_eventWidget->updateImage(url, px);
        });
        connect(m_repo, &EvwRepository::eventsListReady, this,
                [this](const QVector<EventSummary>& events, bool /*fromCache*/) {
            EventSummary upcoming;
            for (const auto& ev : events) {
                if (ev.isUpcoming) {
                    upcoming = ev;
                    break;
                }
            }
            m_catalogWidget->setUpcomingEvent(upcoming);
        });
        m_repo->fetchEventsList();

        // Load cached portal catalog off the GUI thread so startup never blocks on disk I/O
        const CacheStore cache = m_repo->cache();
        QPointer<LivePortalView> self(this);
        (void)QtConcurrent::run([cache, self]() {
            const QByteArray cachedCat = cache.loadJson(QStringLiteral("portal_catalog"), 86400);
            if (cachedCat.isEmpty()) return;
            const auto doc = QJsonDocument::fromJson(cachedCat);
            if (!doc.isObject()) return;
            PortalCatalog cat = parsePortalCatalogJson(doc.object(), false);
            cat.loading = false;
            const QString sig = effectiveCatalogSignature(cat);
            QMetaObject::invokeMethod(qApp, [self, cat = std::move(cat), sig]() mutable {
                if (!self || !self->m_catalog.sections.isEmpty()) return;
                self->m_catalog = std::move(cat);
                self->m_lastCatalogSignature = sig;
                self->m_catalogWidget->setCatalog(self->m_catalog);
                self->publishAuthState();
            }, Qt::QueuedConnection);
        });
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
    setGlobalPlayerFilter(false);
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
        m_pollInFlight = false;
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
    m_pollTimer->setInterval(300);
    updatePollTimerState(false);
}

void LivePortalView::updatePollTimerState(bool immediateRefresh) {
    if (!m_pollTimer) return;
    const QWidget* win = window();
    const bool windowShown = isVisible() && (!win || !win->isMinimized());
    const bool shouldPoll = m_initialized && m_active && windowShown;
    if (shouldPoll) {
        if (!m_pollTimer->isActive()) {
            m_pollTimer->start();
            if (immediateRefresh && m_pageLoaded) {
                QTimer::singleShot(0, this, &LivePortalView::pollBridgeSnapshot);
            }
        }
    } else if (m_pollTimer->isActive()) {
        m_pollTimer->stop();
    }
}

void LivePortalView::setActive(bool active) {
    m_active = active;
    updatePollTimerState(active);
}

void LivePortalView::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updatePollTimerState(true);
}

void LivePortalView::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    if (m_controlsHideTimer && m_controlsHideTimer->isActive()) {
        m_controlsHideTimer->stop();
    }
    if (m_saveAudioTimer && m_saveAudioTimer->isActive()) {
        m_saveAudioTimer->stop();
        saveAudioPrefs();
    }
    updatePollTimerState(false);
}

void LivePortalView::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        updatePollTimerState(true);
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

void LivePortalView::setGlobalPlayerFilter(bool enabled) {
    if (!qApp || m_globalFilterInstalled == enabled) return;
    m_globalFilterInstalled = enabled;
    if (enabled) {
        qApp->installEventFilter(this);
    } else {
        qApp->removeEventFilter(this);
    }
}

bool LivePortalView::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_stagePage && event->type() == QEvent::Resize) {
        layoutStageOverlays();
    } else if (m_mode == Mode::Player && isVisible() && isActiveWindow()) {
        switch (event->type()) {
            case QEvent::KeyPress: {
                auto* ke = static_cast<QKeyEvent*>(event);
                if (ke->key() == Qt::Key_Escape && m_isFullscreen) {
                    applyFullscreenState(false);
                    return true;
                }
                revealPlayerControls();
                break;
            }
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
    setGlobalPlayerFilter(mode == Mode::Player);
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.resetSnapshotCache();"));
    if (mode == Mode::Catalog) {
        m_playerOnlyApplied = false;
        m_audioAppliedForVideo = false;
        m_autoPlaySent = false;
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
        m_pollTimer->setInterval(300);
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
        m_pollTimer->setInterval(isPlayer ? 450 : 750);
    }
    updatePollTimerState(false);
}

} // namespace evw
