#pragma once

#include "model/EvwModels.h"
#include "ui/ResultsMatchRow.h"
#include <QHash>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QVector>
#include <QWidget>
#include <functional>
#include <utility>

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace evw {
class EvwRepository;

class ResultsView : public QWidget {
    Q_OBJECT
public:
    explicit ResultsView(EvwRepository* repo, QWidget* parent = nullptr);
    void preloadData();
    void prewarmFirstPage();
    void ensureLoaded();
    void refresh();
    void setAntiSpoiler(bool enabled);
    void focusSearch();

private:
    struct AvatarSlot {
        QPointer<QLabel> label;
        QString athleteName;
        bool isWinner = false;
        bool isDimmed = false;
        int side = 0; // 0 neutral, 1 East (blue), 2 West (red)
    };

    void updateSpoilerButtonStyle();
    void renderResults();
    void appendNextBatch(int count);
    void populateMatchRow(QFrame* rowFrame, const ResultEvent& ev, const MatchResult& m, bool revealed,
                          const std::function<void()>& onRevealChanged = nullptr);
    void applyAvatar(const AvatarSlot& slot);
    void insertAthletePhoto(const QString& key, const QString& url);
    void refreshPendingAvatars();
    void refreshDivisionLabels();
    void updateImageLabels(const QString& url, const QPixmap& px);
    QString lookupAthletePhoto(const QString& name) const;

    EvwRepository* m_repo = nullptr;
    QString m_promotion = QStringLiteral("EVW");
    bool m_antiSpoiler = true;
    QLabel* m_countPill = nullptr;
    QPushButton* m_evwBtn = nullptr;
    QPushButton* m_kottBtn = nullptr;
    QPushButton* m_spoilerBtn = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_listContainer = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
    QPushButton* m_loadMoreBtn = nullptr;
    QVector<ResultEvent> m_evwEvents;
    QVector<ResultEvent> m_kottEvents;
    QVector<std::pair<ResultEvent, QVector<MatchResult>>> m_filteredEvents;
    int m_renderedEventsCount = 0;
    int m_renderGen = 0;
    QSet<QString> m_revealedMatches;
    QHash<QString, QString> m_athletePhotos;
    QHash<QString, QString> m_athletePhotosByLastInit;
    QHash<QString, QString> m_divisionWeights;
    QHash<QString, QVector<AvatarSlot>> m_imageSlots;
    QVector<AvatarSlot> m_pendingAvatars;
    QVector<QPair<QPointer<QLabel>, QString>> m_divisionLabels;
    QVector<ResultsMatchRowRef> m_renderedRows;
    QVector<ResultsToggleAllRef> m_toggleAllRefs;
    bool m_dataRequested = false;
    bool m_loaded = false;
    bool m_hasError = false;
};

} // namespace evw
