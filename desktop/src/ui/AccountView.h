#pragma once

#include <QWidget>

class QLabel;
class QPushButton;

namespace evw {

class ToggleSwitch;

class AccountView : public QWidget {
    Q_OBJECT
public:
    explicit AccountView(QWidget* parent = nullptr);

    void setAuthState(bool known, bool loggedIn);
    static bool antiSpoilerDefault();

signals:
    void signInRequested();
    void signOutRequested();
    void clearCacheRequested();
    void refreshAllRequested();
    void antiSpoilerDefaultChanged(bool enabled);

private:
    QLabel* m_avatar = nullptr;
    QLabel* m_statusTitle = nullptr;
    QLabel* m_statusDesc = nullptr;
    QLabel* m_statusBadge = nullptr;
    QPushButton* m_signInBtn = nullptr;
    QPushButton* m_signOutBtn = nullptr;
    QLabel* m_cacheFeedback = nullptr;
    ToggleSwitch* m_spoilerToggle = nullptr;
};

} // namespace evw
