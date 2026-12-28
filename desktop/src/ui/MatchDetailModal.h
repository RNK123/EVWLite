#pragma once

#include "data/MatchMetadata.h"
#include <QColor>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QVector>
#include <QWidget>

class QEvent;
class QFrame;
class QKeyEvent;
class QLabel;
class QMouseEvent;
class QPaintEvent;
class QVBoxLayout;

namespace evw {

class EvwRepository;

class MatchDetailModal : public QWidget {
    Q_OBJECT
public:
    static MatchDetailModal* open(QWidget* host,
                                  EvwRepository* repo,
                                  const QVector<ResolvedMatchMetadata>& matches,
                                  int initialIndex = 0,
                                  bool spoilerSafe = true);

    explicit MatchDetailModal(EvwRepository* repo,
                              const QVector<ResolvedMatchMetadata>& matches,
                              int initialIndex,
                              bool spoilerSafe,
                              QWidget* parentWindow);
    ~MatchDetailModal() override;

    void showIndex(int index);
    void closeModal();

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct AvatarTarget {
        QPointer<QLabel> label;
        QColor borderColor;
        int diameter = 48;
    };

    void rebuildCard();
    void onImageReady(const QString& url, const QPixmap& px);
    void syncGeometryToParent();
    QWidget* buildAthleteCard(const AthleteTapeInfo& info, const QColor& accent, QWidget* parent);

    QPointer<QWidget> m_parentWindow;
    EvwRepository* m_repo = nullptr;
    QVector<ResolvedMatchMetadata> m_matches;
    int m_index = 0;
    bool m_defaultSpoilerSafe = true;
    QSet<int> m_revealedIndices;

    QFrame* m_card = nullptr;
    QVBoxLayout* m_cardLayout = nullptr;
    QPointer<QLabel> m_posterLabel;
    QString m_currentPosterUrl;
    QSize m_posterTargetSize;
    QHash<QString, QVector<AvatarTarget>> m_avatarTargets;
};

} // namespace evw
