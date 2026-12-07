#pragma once

#include "model/EvwModels.h"
#include <QHash>
#include <QPair>
#include <QPointer>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace evw {
class EvwRepository;

class RankingsView : public QWidget {
    Q_OBJECT
public:
    explicit RankingsView(EvwRepository* repo, QWidget* parent = nullptr);
    void prewarmFirstPage();
    void ensureLoaded();
    void refresh();
    void focusSearch();

private:
    void applyFilters();
    void appendNextBatch(int count);
    void updateImageLabels(const QString& url, const QPixmap& px);
    void resetFilters();

    EvwRepository* m_repo = nullptr;
    QString m_armFilter = QStringLiteral("All");
    QLabel* m_countPill = nullptr;
    QPushButton* m_allBtn = nullptr;
    QPushButton* m_rightBtn = nullptr;
    QPushButton* m_leftBtn = nullptr;
    QComboBox* m_divCombo = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_listContainer = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
    QPushButton* m_loadMoreBtn = nullptr;
    QVector<RankingDivision> m_divisions;
    QVector<RankingDivision> m_filteredDivisions;
    int m_renderedDivsCount = 0;
    int m_renderGen = 0;
    QString m_activeQuery;
    QHash<QString, QVector<QPair<QPointer<QLabel>, bool>>> m_imageTargets;
    bool m_loaded = false;
    bool m_hasError = false;
};

} // namespace evw
