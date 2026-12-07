#include "ui/MainWindow.h"
#include "data/EvwRepository.h"
#include "ui/AccountView.h"
#include "ui/EventsView.h"
#include "ui/LivePortalView.h"
#include "ui/RankingsView.h"
#include "ui/ResultsView.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace evw {

namespace {
constexpr int kTopBarHeight = 60;
} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("EVWLite — East vs West & King of the Table"));
    setMinimumSize(900, 620);
    resize(1380, 880);

    m_repo = new EvwRepository(this);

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

    m_indicator = new QFrame(m_topBar);
    m_indicator->setObjectName(QStringLiteral("TabIndicator"));
    m_indicator->setGeometry(0, kTopBarHeight - 3, 0, 3);
    m_indicatorAnim = new QPropertyAnimation(m_indicator, "geometry", this);
    m_indicatorAnim->setDuration(220);
    m_indicatorAnim->setEasingCurve(QEasingCurve::OutCubic);

    // ── Pages ──
    m_stack = new QStackedWidget(central);
    m_liveView = new LivePortalView(m_repo, m_stack);
    m_eventsView = new EventsView(m_repo, m_stack);
    m_rankingsView = new RankingsView(m_repo, m_stack);
    m_resultsView = new ResultsView(m_repo, m_stack);
    m_accountView = new AccountView(m_stack);

    m_stack->addWidget(m_liveView);     // PageHome
    m_stack->addWidget(m_eventsView);   // PageEvents
    m_stack->addWidget(m_rankingsView); // PageRankings
    m_stack->addWidget(m_resultsView);  // PageResults
    m_stack->addWidget(m_accountView);  // PageAccount

    root->addWidget(m_topBar);
    root->addWidget(m_stack, 1);
    setCentralWidget(central);

    // ── Wiring ──
    connect(m_search, &QLineEdit::textChanged, m_liveView, &LivePortalView::setCatalogSearch);

    connect(m_liveView, &LivePortalView::openEventsRequested, this, [this]() { showPage(PageEvents); });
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
        m_topBar->setVisible(!enter);
        if (enter) showFullScreen();
        else showNormal();
    });

    auto* f11 = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(f11, &QShortcut::activated, this, [this]() {
        if (m_currentPage == PageHome) {
            m_liveView->toggleFullscreen();
        } else if (isFullScreen()) {
            showNormal();
        } else {
            showFullScreen();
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

    QTimer::singleShot(400, this, [this]() {
        m_eventsView->preloadData();
        m_resultsView->preloadData();
    });
    QTimer::singleShot(750, this, [this]() {
        m_rankingsView->prewarmFirstPage();
        m_resultsView->prewarmFirstPage();
    });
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
    if (page != PageHome) {
        m_liveView->exitFullscreenIfActive();
        if (!m_topBar->isVisible()) m_topBar->setVisible(true);
    }
    const bool changed = (page != m_currentPage) || m_stack->currentIndex() != pageIdx;
    m_currentPage = page;
    m_stack->setCurrentIndex(pageIdx);

    const int activeTab = tabForPage(page);
    for (int i = 0; i < m_tabs.size(); ++i) {
        m_tabs[i]->setProperty("active", i == activeTab);
        repolishWidget(m_tabs[i]);
    }
    moveIndicator(animate);
    m_search->setVisible(page == PageHome);

    // Quick fade-in for native pages (never on the WebEngine-backed home page)
    if (animate && changed && page != PageHome) {
        QPointer<QWidget> safeW(m_stack->currentWidget());
        if (safeW) {
            auto* effect = new QGraphicsOpacityEffect(safeW);
            effect->setOpacity(0.25);
            safeW->setGraphicsEffect(effect);
            auto* fade = new QPropertyAnimation(effect, "opacity", effect);
            fade->setDuration(130);
            fade->setStartValue(0.25);
            fade->setEndValue(1.0);
            fade->setEasingCurve(QEasingCurve::OutCubic);
            connect(fade, &QPropertyAnimation::finished, effect, [safeW]() {
                if (safeW) safeW->setGraphicsEffect(nullptr);
            });
            fade->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }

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
    const QRect target(topLeft.x() + 12, kTopBarHeight - 3, std::max(12, tab->width() - 24), 3);
    m_indicatorAnim->stop();
    if (animate && m_indicator->width() > 0 && isVisible()) {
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
    m_accountChip->setProperty("connected", connected);
    m_accountChip->setText(connected ? QStringLiteral("Mon compte") : QStringLiteral("Se connecter"));
    m_accountChip->setIcon(makeVectorIcon(UiIcon::User, connected ? pal::successBright() : pal::westBright(), 15));
    m_accountChip->setToolTip(connected
        ? QStringLiteral("Connecté à EVW Sports — ouvrir le compte")
        : QStringLiteral("Se connecter à ton compte EVW Sports"));
    repolishWidget(m_accountChip);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, [this]() { moveIndicator(false); });
}

void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    QTimer::singleShot(0, this, [this]() { moveIndicator(false); });
}

} // namespace evw
