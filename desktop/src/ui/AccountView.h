#pragma once

#include <QWidget>

class QLabel;
class QProgressBar;
class QPushButton;

namespace evw {

class AppUpdater;
class ToggleSwitch;

class AccountView : public QWidget {
    Q_OBJECT
public:
    explicit AccountView(AppUpdater* updater, QWidget* parent = nullptr);

    void setAuthState(bool known, bool loggedIn);
    static bool antiSpoilerDefault();

signals:
    void signInRequested();
    void signOutRequested();
    void clearCacheRequested();
    void refreshAllRequested();
    void antiSpoilerDefaultChanged(bool enabled);

private:
    void syncUpdateUi();

    AppUpdater* m_updater = nullptr;
    QLabel* m_avatar = nullptr;
    QLabel* m_statusTitle = nullptr;
    QLabel* m_statusDesc = nullptr;
    QLabel* m_statusBadge = nullptr;
    QPushButton* m_signInBtn = nullptr;
    QPushButton* m_signOutBtn = nullptr;
    QLabel* m_cacheFeedback = nullptr;
    ToggleSwitch* m_spoilerToggle = nullptr;
    ToggleSwitch* m_autoUpdateToggle = nullptr;
    QLabel* m_updateStatusLbl = nullptr;
    QProgressBar* m_updateProgress = nullptr;
    QPushButton* m_updateActionBtn = nullptr;
    QPushButton* m_updateNotesBtn = nullptr;
};

} // namespace evw
