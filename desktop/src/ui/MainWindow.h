#pragma once

#include <QMainWindow>
#include <QRect>
#include <QVector>

class QFrame;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPropertyAnimation;
class QPushButton;
class QStackedWidget;

namespace evw {

class AccountView;
class AppUpdater;
class EvwRepository;
class EventsView;
class LivePortalView;
class RankingsView;
class ResultsView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    enum Page { PageHome = 0, PageEvents, PageRankings, PageResults, PageAccount };

    void switchTab(int tabIndex);
    void showPage(Page page, bool animate = true);
    void moveIndicator(bool animate);
    void updateAccountChip(bool known, bool loggedIn);
    void syncUpdateBanner(bool exitingFullscreen = false);
    void setWindowFullscreen(bool enter, bool hideChrome);
    int tabForPage(Page page) const;

    EvwRepository* m_repo = nullptr;
    AppUpdater* m_updater = nullptr;
    QWidget* m_topBar = nullptr;
    QFrame* m_updateBanner = nullptr;
    QLabel* m_updateBannerBadge = nullptr;
    QLabel* m_updateBannerText = nullptr;
    QProgressBar* m_updateBannerProgress = nullptr;
    QPushButton* m_updateBannerAction = nullptr;
    QPushButton* m_updateBannerNotes = nullptr;
    QPushButton* m_updateBannerDismiss = nullptr;
    bool m_updateBannerDismissed = false;
    QStackedWidget* m_stack = nullptr;
    QVector<QPushButton*> m_tabs;
    QWidget* m_indicator = nullptr;
    QPropertyAnimation* m_indicatorAnim = nullptr;
    QPropertyAnimation* m_pageFadeAnim = nullptr;
    QWidget* m_fadingPage = nullptr;
    QLineEdit* m_search = nullptr;
    QPushButton* m_accountChip = nullptr;
    Page m_currentPage = PageHome;
    Qt::WindowStates m_preFullscreenState = Qt::WindowNoState;
    QRect m_preFullscreenGeometry;
    bool m_chromeHiddenForFullscreen = false;

    EventsView* m_eventsView = nullptr;
    LivePortalView* m_liveView = nullptr;
    RankingsView* m_rankingsView = nullptr;
    ResultsView* m_resultsView = nullptr;
    AccountView* m_accountView = nullptr;
};

} // namespace evw
