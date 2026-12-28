#pragma once

#include "model/EvwModels.h"
#include <QWebEngineFullScreenRequest>
#include <QWidget>
#include <cstdint>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class QVBoxLayout;
class QWebEngineProfile;
class QWebEngineView;

namespace evw {

class EvwRepository;
class EventNativeWidget;
class PlayerControlBar;
class PortalCatalogWidget;
namespace motion { class LivePulseBadge; }

class LivePortalView : public QWidget {
    Q_OBJECT
public:
    explicit LivePortalView(EvwRepository* repo, QWidget* parent = nullptr);
    ~LivePortalView() override;

    void ensureInitialized();
    void setActive(bool active);
    void toggleFullscreen();
    void exitFullscreenIfActive();
    void startSignIn();
    void signOut();
    void clearCache();
    void refreshPortal();
    void setCatalogSearch(const QString& query);
    bool isLoggedIn() const { return m_catalog.authKnown && m_catalog.loggedIn; }

signals:
    void fullscreenRequested(bool enter);
    void authStateChanged(bool known, bool loggedIn);
    void openEventsRequested(int eventId = -1, const QString& eventSlug = {});

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;

private slots:
    void handleFullScreenRequest(QWebEngineFullScreenRequest request);
    void pollBridgeSnapshot();
    void hidePlayerControls();

private:
    enum class Mode : std::uint8_t { Catalog, EventNative, Player, PortalWeb, Login };

    void runJs(const QString& js);
    void dispatchOpenTile(const PortalTile& tile);
    void returnToCatalog();
    void applyFullscreenState(bool enter);
    void setMode(Mode mode);
    void publishAuthState();
    void updatePollTimerState(bool immediateRefresh = false);
    void layoutStageOverlays();
    void setGlobalPlayerFilter(bool enabled);
    void revealPlayerControls();
    void loadAudioPrefs();
    void saveAudioPrefs();
    void applySavedAudioToPlayer();

    EvwRepository* m_repo = nullptr;
    QStackedWidget* m_stack = nullptr;

    PortalCatalogWidget* m_catalogWidget = nullptr;
    EventNativeWidget* m_eventWidget = nullptr;

    QWidget* m_stagePage = nullptr;
    QWidget* m_webHolder = nullptr;
    QWidget* m_stageTopBar = nullptr;
    QLabel* m_stageTitle = nullptr;
    motion::LivePulseBadge* m_liveBadge = nullptr;
    QPushButton* m_stageFsBtn = nullptr;
    QVBoxLayout* m_webContainerLayout = nullptr;
    PlayerControlBar* m_playerBar = nullptr;

    QWebEngineProfile* m_profile = nullptr;
    QWebEngineView* m_webView = nullptr;
    QTimer* m_pollTimer = nullptr;
    QTimer* m_controlsHideTimer = nullptr;
    QTimer* m_saveAudioTimer = nullptr;
    Mode m_mode = Mode::Catalog;
    PortalCatalog m_catalog;
    PortalTile m_selectedTile;
    PortalDialogState m_dialogState;
    PlayerState m_playerState;
    bool m_initialized = false;
    bool m_active = true;
    bool m_pageLoaded = false;
    bool m_hasPendingTile = false;
    PortalTile m_pendingTile;
    bool m_autoPlaySent = false;
    bool m_seenLoggedOutInLogin = false;
    bool m_isFullscreen = false;
    bool m_playerOnlyApplied = false;
    bool m_controlsVisible = true;
    int m_loginConfirmCount = 0;
    int m_logoutConfirmCount = 0;
    qint64 m_initTimestampMs = 0;
    qint64 m_lastJsActivityMs = 0;
    qint64 m_lastUserAudioCmdMs = 0;
    qint64 m_lastRevealMs = 0;
    double m_savedVolume = 1.0;
    double m_lastNonZeroVolume = 1.0;
    bool m_savedMuted = false;
    bool m_audioAppliedForVideo = false;
    bool m_globalFilterInstalled = false;
    bool m_pollInFlight = false;
    QString m_lastCatalogSignature;
    int m_lastAuthPublished = -1;
};

} // namespace evw
