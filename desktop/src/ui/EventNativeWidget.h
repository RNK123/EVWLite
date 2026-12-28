#pragma once

#include "model/EvwModels.h"
#include <QHash>
#include <QPointer>
#include <QWidget>

class QBoxLayout;
class QEvent;
class QFrame;
class QLabel;
class QPushButton;
class QResizeEvent;
class QScrollArea;
class QTimer;
class QVBoxLayout;

namespace evw {
namespace motion { class LivePulseBadge; }

class EvwRepository;

class EventNativeWidget : public QWidget {
    Q_OBJECT
public:
    explicit EventNativeWidget(EvwRepository* repo, QWidget* parent = nullptr);

    void setState(const PortalTile& tile, const PortalDialogState& dialog, bool loggedIn);
    void updateImage(const QString& url, const QPixmap& px);
    void setIncludedMatches(MatchTier tier, const QVector<Matchup>& matches);

signals:
    void backRequested();
    void signInRequested();
    void actionTriggered(const evw::PortalDialogAction& action);

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void updateResponsiveLayout();
    void applyPosterPixmap();
    void updateDescriptionDisplay();

    EvwRepository* m_repo = nullptr;
    QScrollArea* m_scroll = nullptr;
    QLabel* m_topTitle = nullptr;
    QFrame* m_card = nullptr;
    QBoxLayout* m_heroSplit = nullptr;
    QLabel* m_poster = nullptr;
    motion::LivePulseBadge* m_liveBadge = nullptr;
    QLabel* m_badge = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_subtitle = nullptr;
    QWidget* m_actionsWidget = nullptr;
    QVBoxLayout* m_actionsLayout = nullptr;
    QFrame* m_descDivider = nullptr;
    QLabel* m_descHeader = nullptr;
    QLabel* m_desc = nullptr;
    QPushButton* m_descToggleBtn = nullptr;
    QWidget* m_includedBox = nullptr;
    QVBoxLayout* m_includedLayout = nullptr;
    QHash<QString, QVector<QPointer<QLabel>>> m_includedTargets;
    MatchTier m_includedTier = MatchTier::Other;
    QVector<Matchup> m_includedMatches;

    QString m_currentImageUrl;
    QString m_currentTileKey;
    QString m_fullDescription;
    bool m_descExpanded = false;
    bool m_isWide = true;
    int m_lastLayoutHostW = -1;
    QTimer* m_resizeTimer = nullptr;
    QString m_lastBadgeKey;
    QHash<QString, QVector<QPointer<QLabel>>> m_imageTargets;
};

} // namespace evw
