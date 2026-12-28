#include "ui/MainWindow.h"
#include "data/AppUpdater.h"
#include "data/EvwRepository.h"
#include "ui/AccountView.h"
#include "ui/EventsView.h"
#include "ui/LivePortalView.h"
#include "ui/RankingsView.h"
#include "ui/ResultsView.h"
#include "ui/Motion.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QDesktopServices>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace evw {

namespace {
constexpr int kTopBarHeight = 60;

class PillIndicatorWidget : public QWidget {
public:
    explicit PillIndicatorWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.0, 4.0, 0.0, -1.0);
        if (r.width() <= 2.0 || r.height() <= 0.0) return;

        // Soft ambient East -> West glow halo above the active pill bar
        QLinearGradient glowGrad = pal::brandGradient(QPointF(r.left(), r.center().y()),
                                                      QPointF(r.right(), r.center().y()));
        QLinearGradient halo(r.left(), r.top() - 4.0, r.left(), r.bottom() + 1.0);
        halo.setColorAt(0.0, QColor(0, 0, 0, 0));
        halo.setColorAt(1.0, pal::withAlpha(pal::eastBright(), 56));
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawRoundedRect(QRectF(r.left() - 2.0, 0.0, r.width() + 4.0, r.bottom() + 1.0), 4.0, 4.0);

        // Crisp glowing East -> West pill bar
        p.setBrush(glowGrad);
        p.drawRoundedRect(r, r.height() * 0.5, r.height() * 0.5);

        // Hairline bright top specular edge
        p.setBrush(QColor(255, 255, 255, 85));
        p.drawRoundedRect(QRectF(r.left() + 2.0, r.top(), qMax(0.0, r.width() - 4.0), 1.0), 0.5, 0.5);
    }
};
} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("EVWLite — East vs West & King of the Table"));
    setMinimumSize(900, 620);
    resize(1380, 880);

    m_repo = new EvwRepository(this);
    m_updater = new AppUpdater(this);

    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("CentralRoot"));
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Top navigation bar ──
    m_topBar = new QWidget(central);
    m_topBar->setObjectName(QStringLiteral("TopBar"));
    m_topBar->setAttribute(Qt::WA_StyledBackground, true);
    m_topBar->setFixedHeight(kTopBarHeight);
    auto* bar = new QHBoxLayout(m_topBar);
    bar->setContentsMargins(22, 0, 18, 0);
    bar->setSpacing(4);

    bar->addWidget(new BrandMark(m_topBar), 0, Qt::AlignVCenter);
    bar->addSpacing(26);

    const QStringList tabLabels = {
        QStringLiteral("ACCUEIL"),
        QStringLiteral("CLASSEMENTS"),
        QStringLiteral("RÉSULTATS"),
        QStringLiteral("COMPTE"),
    };
    for (int i = 0; i < tabLabels.size(); ++i) {
        auto* tab = new QPushButton(tabLabels[i], m_topBar);
        tab->setObjectName(QStringLiteral("TabBtn"));
        tab->setCursor(Qt::PointingHandCursor);
        tab->setFixedHeight(38);
        tab->setFocusPolicy(Qt::TabFocus);
        tab->setToolTip(QStringLiteral("Ctrl+%1").arg(i + 1));
        connect(tab, &QPushButton::clicked, this, [this, i]() { switchTab(i); });
        bar->addWidget(tab, 0, Qt::AlignVCenter);
        m_tabs.append(tab);

        auto* sc = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        connect(sc, &QShortcut::activated, this, [this, i]() { switchTab(i); });
    }
    bar->addStretch(1);

    m_search = new QLineEdit(m_topBar);
    m_search->setObjectName(QStringLiteral("TopSearch"));
    m_search->setPlaceholderText(QStringLiteral("Rechercher un PPV, un replay…"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedSize(280, 36);
    m_search->addAction(makeVectorIcon(UiIcon::Search, pal::muted(), 15), QLineEdit::LeadingPosition);
    bar->addWidget(m_search, 0, Qt::AlignVCenter);
    bar->addSpacing(10);

    m_accountChip = new QPushButton(QStringLiteral("Se connecter"), m_topBar);
    m_accountChip->setObjectName(QStringLiteral("AccountChip"));
    m_accountChip->setCursor(Qt::PointingHandCursor);
    m_accountChip->setFixedHeight(34);
    m_accountChip->setIconSize(QSize(15, 15));
    bar->addWidget(m_accountChip, 0, Qt::AlignVCenter);

    m_indicator = new PillIndicatorWidget(m_topBar);
    m_indicator->setObjectName(QStringLiteral("TabIndicator"));
    m_indicator->setGeometry(0, kTopBarHeight - 8, 0, 8);
    m_indicatorAnim = new QPropertyAnimation(m_indicator, "geometry", this);
    m_indicatorAnim->setDuration(220);
    m_indicatorAnim->setEasingCurve(QEasingCurve::OutQuint);

    // ── Update banner (hidden unless a newer release is available) ──
    m_updateBanner = new QFrame(central);
    m_updateBanner->setObjectName(QStringLiteral("UpdateBanner"));
    m_updateBanner->setFixedHeight(44);
    m_updateBanner->setVisible(false);
    auto* ub = new QHBoxLayout(m_updateBanner);
    ub->setContentsMargins(22, 0, 18, 0);
    ub->setSpacing(10);

    m_updateBannerBadge = new QLabel(QStringLiteral("MISE À JOUR"), m_updateBanner);
    m_updateBannerBadge->setObjectName(QStringLiteral("UpdateBannerBadge"));
    m_updateBannerText = new QLabel(m_updateBanner);
    m_updateBannerText->setObjectName(QStringLiteral("UpdateBannerText"));
    m_updateBannerProgress = new QProgressBar(m_updateBanner);
    m_updateBannerProgress->setObjectName(QStringLiteral("UpdateProgress"));
    m_updateBannerProgress->setFixedWidth(150);
    m_updateBannerProgress->setTextVisible(false);
    m_updateBannerProgress->setVisible(false);

    m_updateBannerNotes = new QPushButton(QStringLiteral("Notes"), m_updateBanner);
    m_updateBannerNotes->setObjectName(QStringLiteral("SecondaryBtn"));
    m_updateBannerNotes->setCursor(Qt::PointingHandCursor);
    m_updateBannerNotes->setFixedHeight(28);

    m_updateBannerAction = new QPushButton(QStringLiteral("Mettre à jour"), m_updateBanner);
    m_updateBannerAction->setObjectName(QStringLiteral("PrimaryBtn"));
    m_updateBannerAction->setCursor(Qt::PointingHandCursor);
    m_updateBannerAction->setFixedHeight(28);
    m_updateBannerAction->setIcon(makeVectorIcon(UiIcon::Download, Qt::white, 13));
    m_updateBannerAction->setIconSize(QSize(13, 13));

    m_updateBannerDismiss = new QPushButton(m_updateBanner);
    m_updateBannerDismiss->setObjectName(QStringLiteral("PlayerIconBtn"));
    m_updateBannerDismiss->setCursor(Qt::PointingHandCursor);
    m_updateBannerDismiss->setFixedSize(26, 26);
    m_updateBannerDismiss->setIcon(makeVectorIcon(UiIcon::Close, pal::muted(), 13));
    m_updateBannerDismiss->setToolTip(QStringLiteral("Masquer pour cette session"));

    ub->addWidget(m_updateBannerBadge, 0, Qt::AlignVCenter);
    ub->addWidget(m_updateBannerText, 1, Qt::AlignVCenter);
    ub->addWidget(m_updateBannerProgress, 0, Qt::AlignVCenter);
    ub->addWidget(m_updateBannerNotes, 0, Qt::AlignVCenter);
    ub->addWidget(m_updateBannerAction, 0, Qt::AlignVCenter);
    ub->addWidget(m_updateBannerDismiss, 0, Qt::AlignVCenter);

    // ── Pages ──
    m_stack = new QStackedWidget(central);
    m_liveView = new LivePortalView(m_repo, m_stack);
    m_eventsView = new EventsView(m_repo, m_stack);
    m_rankingsView = new RankingsView(m_repo, m_stack);
    m_resultsView = new ResultsView(m_repo, m_stack);
    m_accountView = new AccountView(m_updater, m_stack);

    m_stack->addWidget(m_liveView);     // PageHome
    m_stack->addWidget(m_eventsView);   // PageEvents
    m_stack->addWidget(m_rankingsView); // PageRankings
    m_stack->addWidget(m_resultsView);  // PageResults
    m_stack->addWidget(m_accountView);  // PageAccount

    root->addWidget(m_topBar);
    root->addWidget(m_updateBanner);
    root->addWidget(m_stack, 1);
    setCentralWidget(central);

    // ── Wiring ──
    connect(m_search, &QLineEdit::textChanged, m_liveView, &LivePortalView::setCatalogSearch);

    connect(m_liveView, &LivePortalView::openEventsRequested, this, [this](int eventId, const QString& eventSlug) {
        if (eventId >= 0 || !eventSlug.isEmpty()) {
            m_eventsView->selectEvent(eventId, eventSlug);
        }
        showPage(PageEvents);
    });
    connect(m_eventsView, &EventsView::backRequested, this, [this]() { showPage(PageHome); });
    connect(m_eventsView, &EventsView::openLiveRequested, this, [this]() { showPage(PageHome); });

    connect(m_liveView, &LivePortalView::authStateChanged, this, [this](bool known, bool loggedIn) {
        updateAccountChip(known, loggedIn);
        m_accountView->setAuthState(known, loggedIn);
    });
    connect(m_accountChip, &QPushButton::clicked, this, [this]() {
        if (m_liveView->isLoggedIn()) {
            switchTab(3);
        } else {
            showPage(PageHome, false);
            m_liveView->startSignIn();
        }
    });
    connect(m_accountView, &AccountView::signInRequested, this, [this]() {
        showPage(PageHome, false);
        m_liveView->startSignIn();
    });
    connect(m_accountView, &AccountView::signOutRequested, m_liveView, &LivePortalView::signOut);
    connect(m_accountView, &AccountView::clearCacheRequested, m_liveView, &LivePortalView::clearCache);
    connect(m_accountView, &AccountView::antiSpoilerDefaultChanged, m_resultsView, &ResultsView::setAntiSpoiler);
    connect(m_accountView, &AccountView::refreshAllRequested, this, [this]() {
        m_liveView->refreshPortal();
        m_eventsView->refresh();
        m_rankingsView->refresh();
        m_resultsView->refresh();
    });

    connect(m_liveView, &LivePortalView::fullscreenRequested, this, [this](bool enter) {
        setWindowFullscreen(enter, true);
    });

    connect(m_updater, &AppUpdater::updateAvailable, this, [this]() {
        m_updateBannerDismissed = false;
        syncUpdateBanner();
    });
    connect(m_updater, &AppUpdater::stateChanged, this, [this]() { syncUpdateBanner(); });
    connect(m_updater, &AppUpdater::statusChanged, this, [this]() { syncUpdateBanner(); });
    connect(m_updater, &AppUpdater::progressChanged, this, [this](int pct, qint64, qint64) {
        m_updateBannerProgress->setValue(pct);
        m_updateBannerText->setText(
            QStringLiteral("Téléchargement d'EVWLite v%1… %2 %")
                .arg(m_updater->latestRelease().version)
                .arg(pct));
    });
    connect(m_updateBannerAction, &QPushButton::clicked, this, [this]() {
        if (m_updater->state() == AppUpdater::State::Downloading) {
            m_updater->cancel();
        } else if (m_updater->selectedAsset().has_value()) {
            m_updater->downloadAndInstall();
        } else if (!m_updater->latestRelease().htmlUrl.isEmpty()) {
            QDesktopServices::openUrl(QUrl(m_updater->latestRelease().htmlUrl));
        }
    });
    connect(m_updateBannerNotes, &QPushButton::clicked, this, [this]() {
        if (!m_updater->latestRelease().htmlUrl.isEmpty()) {
            QDesktopServices::openUrl(QUrl(m_updater->latestRelease().htmlUrl));
        }
    });
    connect(m_updateBannerDismiss, &QPushButton::clicked, this, [this]() {
        m_updateBannerDismissed = true;
        m_updateBanner->setVisible(false);
    });

    auto* f11 = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(f11, &QShortcut::activated, this, [this]() {
        if (m_currentPage == PageHome) {
            m_liveView->toggleFullscreen();
        } else {
            setWindowFullscreen(!isFullScreen(), false);
        }
    });
    auto* findSc = new QShortcut(QKeySequence::Find, this);
    connect(findSc, &QShortcut::activated, this, [this]() {
        if (m_currentPage == PageRankings) {
            m_rankingsView->focusSearch();
        } else if (m_currentPage == PageResults) {
            m_resultsView->focusSearch();
        } else {
            showPage(PageHome);
            m_search->setFocus();
            m_search->selectAll();
        }
    });

    updateAccountChip(false, false);
    showPage(PageHome, false);

    QTimer::singleShot(450, this, [this]() {
        m_eventsView->preloadData();
        m_resultsView->preloadData();
    });
    if (AppUpdater::autoCheckEnabled()) {
        QTimer::singleShot(2500, this, [this]() {
            m_updater->checkForUpdates(false);
        });
    }
}

int MainWindow::tabForPage(Page page) const {
    switch (page) {
    case PageHome:
    case PageEvents: return 0;
    case PageRankings: return 1;
    case PageResults: return 2;
    case PageAccount: return 3;
    }
    return 0;
}

void MainWindow::switchTab(int tabIndex) {
    static constexpr Page kTabPages[] = {PageHome, PageRankings, PageResults, PageAccount};
    if (tabIndex < 0 || tabIndex >= static_cast<int>(std::size(kTabPages))) return;
    showPage(kTabPages[tabIndex]);
}

void MainWindow::showPage(Page page, bool animate) {
    const int pageIdx = static_cast<int>(page);
    if (pageIdx < 0 || pageIdx >= m_stack->count()) return;
    const Page prevPage = m_currentPage;
    if (page != PageHome) {
        m_liveView->exitFullscreenIfActive();
        if (m_chromeHiddenForFullscreen || !m_topBar->isVisible()) {
            m_chromeHiddenForFullscreen = false;
            m_topBar->setVisible(true);
        }
    }

    // Cancel any running native page fade cleanly
    if (m_pageFadeAnim) {
        m_pageFadeAnim->stop();
        m_pageFadeAnim->deleteLater();
        m_pageFadeAnim = nullptr;
    }
    if (m_fadingPage) {
        m_fadingPage->setGraphicsEffect(nullptr);
        m_fadingPage = nullptr;
    }

    m_currentPage = page;
    m_stack->setCurrentIndex(pageIdx);

    // Subtle fade ONLY between native pages — NEVER apply QGraphicsOpacityEffect to LivePortalView / QWebEngineView!
    const bool nativeTransition = animate && prevPage != page &&
                                  prevPage != PageHome && page != PageHome &&
                                  isVisible() && !isMinimized();
    if (nativeTransition) {
        if (QWidget* incoming = m_stack->widget(pageIdx); incoming && incoming != m_liveView) {
            auto* eff = new QGraphicsOpacityEffect(incoming);
            eff->setOpacity(0.0);
            incoming->setGraphicsEffect(eff);
            m_fadingPage = incoming;
            auto* anim = new QPropertyAnimation(eff, "opacity", this);
            anim->setDuration(165);
            anim->setStartValue(0.0);
            anim->setEndValue(1.0);
            anim->setEasingCurve(QEasingCurve::OutCubic);
            connect(anim, &QPropertyAnimation::finished, this, [this, incoming, anim]() {
                if (m_fadingPage == incoming) {
                    incoming->setGraphicsEffect(nullptr);
                    m_fadingPage = nullptr;
                }
                if (m_pageFadeAnim == anim) {
                    m_pageFadeAnim = nullptr;
                }
                anim->deleteLater();
            });
            m_pageFadeAnim = anim;
            anim->start();
        }
    }

    const int activeTab = tabForPage(page);
    for (int i = 0; i < m_tabs.size(); ++i) {
        const bool isActive = (i == activeTab);
        const QVariant prev = m_tabs[i]->property("active");
        if (!prev.isValid() || prev.toBool() != isActive) {
            m_tabs[i]->setProperty("active", isActive);
            repolishWidget(m_tabs[i]);
        }
    }
    moveIndicator(animate);
    m_search->setVisible(page == PageHome);

    if (page == PageHome) {
        QTimer::singleShot(0, m_liveView, &LivePortalView::ensureInitialized);
    }
    m_liveView->setActive(page == PageHome);
    if (page == PageEvents) m_eventsView->ensureLoaded();
    else if (page == PageRankings) m_rankingsView->ensureLoaded();
    else if (page == PageResults) m_resultsView->ensureLoaded();
}

void MainWindow::moveIndicator(bool animate) {
    const int activeTab = tabForPage(m_currentPage);
    if (activeTab < 0 || activeTab >= m_tabs.size()) return;
    QPushButton* tab = m_tabs[activeTab];
    if (tab->width() <= 0) return;
    const QPoint topLeft = tab->mapTo(m_topBar, QPoint(0, 0));
    const int pillW = std::max(18, tab->width() - 28);
    const int pillX = topLeft.x() + (tab->width() - pillW) / 2;
    const QRect target(pillX, kTopBarHeight - 8, pillW, 8);
    m_indicatorAnim->stop();
    if (animate && m_indicator->width() > 0 && isVisible() && !isMinimized()) {
        m_indicatorAnim->setStartValue(m_indicator->geometry());
        m_indicatorAnim->setEndValue(target);
        m_indicatorAnim->start();
    } else {
        m_indicator->setGeometry(target);
    }
    m_indicator->raise();
}

void MainWindow::updateAccountChip(bool known, bool loggedIn) {
    const bool connected = known && loggedIn;
    const QVariant prev = m_accountChip->property("connected");
    m_accountChip->setText(connected ? QStringLiteral("Mon compte") : QStringLiteral("Se connecter"));
    m_accountChip->setIcon(makeVectorIcon(UiIcon::User, connected ? pal::successBright() : pal::westBright(), 15));
    m_accountChip->setToolTip(connected
        ? QStringLiteral("Connecté à EVW Sports — ouvrir le compte")
        : QStringLiteral("Se connecter à ton compte EVW Sports"));
    if (!prev.isValid() || prev.toBool() != connected) {
        m_accountChip->setProperty("connected", connected);
        repolishWidget(m_accountChip);
    }
}

void MainWindow::setWindowFullscreen(bool enter, bool hideChrome) {
    if (enter) {
        if (!isFullScreen()) {
            m_preFullscreenState = windowState() & ~Qt::WindowFullScreen;
            m_preFullscreenGeometry = (m_preFullscreenState & Qt::WindowMaximized)
                ? normalGeometry()
                : geometry();
        }
        if (hideChrome) {
            m_chromeHiddenForFullscreen = true;
            m_topBar->setVisible(false);
            m_updateBanner->setVisible(false);
        }
        showFullScreen();
        return;
    }

    // Always restore top bar on exit, even if the user switched tabs while fullscreen.
    m_chromeHiddenForFullscreen = false;
    m_topBar->setVisible(true);
    if (m_preFullscreenState & Qt::WindowMaximized) {
        showMaximized();
    } else {
        showNormal();
        if (m_preFullscreenGeometry.isValid()) {
            setGeometry(m_preFullscreenGeometry);
        }
    }
    syncUpdateBanner(/*exitingFullscreen=*/true);
}

void MainWindow::syncUpdateBanner(bool exitingFullscreen) {
    if (!m_updater || !m_updateBanner) return;
    if ((!exitingFullscreen && isFullScreen()) || m_updateBannerDismissed) {
        m_updateBanner->setVisible(false);
        return;
    }
    const auto st = m_updater->state();
    const bool show = (st == AppUpdater::State::UpdateAvailable
                       || st == AppUpdater::State::Downloading
                       || st == AppUpdater::State::Verifying
                       || st == AppUpdater::State::Installing
                       || (st == AppUpdater::State::Error && m_updater->latestRelease().valid()
                           && isNewerVersion(m_updater->latestRelease().version,
                                             m_updater->currentVersion())));
    m_updateBanner->setVisible(show);
    if (!show) return;

    const QString ver = m_updater->latestRelease().version;
    m_updateBannerBadge->setText(QStringLiteral("v%1").arg(ver));
    m_updateBannerNotes->setVisible(!m_updater->latestRelease().htmlUrl.isEmpty());

    const bool inProgress = (st == AppUpdater::State::Downloading
                             || st == AppUpdater::State::Verifying
                             || st == AppUpdater::State::Installing);
    m_updateBannerProgress->setVisible(inProgress);
    m_updateBannerDismiss->setVisible(!inProgress);

    const QString prevActionObj = m_updateBannerAction->objectName();
    if (st == AppUpdater::State::UpdateAvailable) {
        m_updateBannerText->setText(
            QStringLiteral("Nouvelle version EVWLite v%1 disponible (actuelle : v%2)")
                .arg(ver, m_updater->currentVersion()));
        m_updateBannerAction->setEnabled(true);
        m_updateBannerAction->setText(QStringLiteral("Mettre à jour"));
        m_updateBannerAction->setObjectName(QStringLiteral("PrimaryBtn"));
    } else if (st == AppUpdater::State::Downloading) {
        m_updateBannerProgress->setRange(0, 100);
        m_updateBannerProgress->setValue(m_updater->progressPercent());
        m_updateBannerText->setText(
            QStringLiteral("Téléchargement d'EVWLite v%1… %2 %")
                .arg(ver)
                .arg(m_updater->progressPercent()));
        m_updateBannerAction->setEnabled(true);
        m_updateBannerAction->setText(QStringLiteral("Annuler"));
        m_updateBannerAction->setObjectName(QStringLiteral("DangerBtn"));
    } else if (st == AppUpdater::State::Verifying || st == AppUpdater::State::Installing) {
        m_updateBannerProgress->setRange(0, 0);
        m_updateBannerText->setText(m_updater->statusMessage());
        m_updateBannerAction->setEnabled(false);
        m_updateBannerAction->setText(st == AppUpdater::State::Verifying
                                          ? QStringLiteral("Vérification…")
                                          : QStringLiteral("Installation…"));
        m_updateBannerAction->setObjectName(QStringLiteral("SecondaryBtn"));
    } else if (st == AppUpdater::State::Error) {
        m_updateBannerText->setText(m_updater->statusMessage());
        m_updateBannerAction->setEnabled(true);
        m_updateBannerAction->setText(QStringLiteral("Réessayer"));
        m_updateBannerAction->setObjectName(QStringLiteral("PrimaryBtn"));
    }
    if (m_updateBannerAction->objectName() != prevActionObj) {
        repolishWidget(m_updateBannerAction);
    }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, [this]() { moveIndicator(false); });
}

void MainWindow::hideEvent(QHideEvent* event) {
    if (m_indicatorAnim && m_indicatorAnim->state() == QAbstractAnimation::Running) {
        m_indicatorAnim->stop();
    }
    if (m_pageFadeAnim && m_pageFadeAnim->state() == QAbstractAnimation::Running) {
        m_pageFadeAnim->stop();
    }
    if (m_fadingPage) {
        m_fadingPage->setGraphicsEffect(nullptr);
        m_fadingPage = nullptr;
    }
    if (m_liveView) m_liveView->setActive(false);
    QMainWindow::hideEvent(event);
}

void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    if (m_liveView) m_liveView->setActive(m_currentPage == PageHome);
    QTimer::singleShot(0, this, [this]() { moveIndicator(false); });
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        const bool min = isMinimized();
        if (min) {
            if (m_indicatorAnim && m_indicatorAnim->state() == QAbstractAnimation::Running) {
                m_indicatorAnim->stop();
            }
            if (m_pageFadeAnim && m_pageFadeAnim->state() == QAbstractAnimation::Running) {
                m_pageFadeAnim->stop();
            }
            if (m_fadingPage) {
                m_fadingPage->setGraphicsEffect(nullptr);
                m_fadingPage = nullptr;
            }
            if (m_liveView) m_liveView->setActive(false);
        } else if (m_liveView && isVisible()) {
            m_liveView->setActive(m_currentPage == PageHome);
        }
        syncUpdateBanner();
    }
}

} // namespace evw
