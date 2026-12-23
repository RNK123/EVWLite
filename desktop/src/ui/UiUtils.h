#pragma once

#include "ui/UiFormatters.h"
#include "ui/VectorIcons.h"
#include "ui/SmoothScroll.h"

#ifdef QT_WIDGETS_LIB
#include <QAbstractButton>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QStyleOption>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <functional>

namespace evw {

// ── Shared Layout Utility ──

inline void clearLayout(QLayout* lay, int keepTrailing = 0) {
    if (!lay) return;
    while (lay->count() > keepTrailing) {
        QLayoutItem* item = lay->takeAt(0);
        if (!item) break;
        if (QWidget* w = item->widget()) {
            w->hide();
            w->deleteLater();
        } else if (QLayout* sub = item->layout()) {
            clearLayout(sub, 0);
        }
        delete item;
    }
}

// ── ClickableCard: QSS-styled card supporting hover, focus, keyboard & clicked() signal ──

class ClickableCard : public QAbstractButton {
public:
    explicit ClickableCard(QWidget* parent = nullptr) : QAbstractButton(parent) {
        setObjectName(QStringLiteral("ClickableCard"));
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QStyleOption opt;
        opt.initFrom(this);
        if (isDown()) {
            opt.state |= QStyle::State_Sunken;
        }
        QPainter p(this);
        style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
    }
};

// ── EvwComboBox: QComboBox with crisp QPainter vector chevron (always visible under QSS) ──

class EvwComboBox : public QComboBox {
public:
    explicit EvwComboBox(QWidget* parent = nullptr) : QComboBox(parent) {
        setAttribute(Qt::WA_Hover, true);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QColor color = !isEnabled()
            ? pal::dim()
            : ((underMouse() || hasFocus()) ? pal::text() : pal::muted());
        const int sz = (width() <= 84) ? 11 : 13;
        const QPixmap chevron = renderVectorIconPixmap(UiIcon::ChevronDown, color, sz);
        const int dropW = (width() <= 84) ? 18 : 24;
        const int x = width() - (dropW + sz) / 2 - 2;
        const int y = (height() - sz) / 2;
        p.drawPixmap(x, y, chevron);
    }
};

// ── Compact Vertical Pill Helper ──

inline QLabel* makeCompactPill(const QString& text, const QString& objectName, QWidget* parent, int fixedHeight = 24) {
    auto* pill = new QLabel(text, parent);
    pill->setObjectName(objectName);
    pill->setAlignment(Qt::AlignCenter);
    pill->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    if (fixedHeight > 0) pill->setFixedHeight(fixedHeight);
    return pill;
}

// ── Reusable Skeleton & Empty/Error State Cards ──

inline QFrame* createSkeletonCard(QWidget* parent, int mediaHeight = 152, int lines = 2) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("SkeletonCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(12, 12, 12, 14);
    lay->setSpacing(10);

    if (mediaHeight > 0) {
        auto* media = new QFrame(card);
        media->setObjectName(QStringLiteral("SkeletonBlock"));
        media->setFixedHeight(mediaHeight);
        lay->addWidget(media);
    }

    for (int i = 0; i < lines; ++i) {
        auto* bar = new QFrame(card);
        bar->setObjectName(QStringLiteral("SkeletonBlock"));
        bar->setFixedHeight(i == 0 ? 15 : 11);
        if (i == lines - 1 && lines > 1) {
            auto* row = new QHBoxLayout();
            row->setContentsMargins(0, 0, 0, 0);
            row->addWidget(bar, 3);
            row->addStretch(2);
            lay->addLayout(row);
        } else {
            lay->addWidget(bar);
        }
    }
    return card;
}

inline QFrame* createStateCard(QWidget* parent,
                               UiIcon icon,
                               const QString& title,
                               const QString& subtitle,
                               const QString& actionText = QString(),
                               const std::function<void()>& onAction = nullptr,
                               const QColor& iconColor = QColor(0x8A, 0x94, 0xA6)) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("StateCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(32, 42, 32, 42);
    lay->setSpacing(10);
    lay->setAlignment(Qt::AlignCenter);

    auto* iconBadge = new QLabel(card);
    iconBadge->setObjectName(QStringLiteral("StateCardIcon"));
    iconBadge->setFixedSize(56, 56);
    iconBadge->setAlignment(Qt::AlignCenter);
    iconBadge->setPixmap(renderVectorIconPixmap(icon, iconColor, 24));
    lay->addWidget(iconBadge, 0, Qt::AlignCenter);

    auto* titleLbl = new QLabel(title, card);
    titleLbl->setObjectName(QStringLiteral("StateCardTitle"));
    titleLbl->setAlignment(Qt::AlignCenter);
    titleLbl->setWordWrap(true);
    lay->addWidget(titleLbl);

    if (!subtitle.isEmpty()) {
        auto* subLbl = new QLabel(subtitle, card);
        subLbl->setObjectName(QStringLiteral("StateCardSub"));
        subLbl->setAlignment(Qt::AlignCenter);
        subLbl->setWordWrap(true);
        subLbl->setMaximumWidth(460);
        lay->addWidget(subLbl, 0, Qt::AlignCenter);
    }

    if (!actionText.isEmpty() && onAction) {
        lay->addSpacing(6);
        auto* btn = new QPushButton(actionText, card);
        btn->setObjectName(QStringLiteral("PrimaryBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        QObject::connect(btn, &QPushButton::clicked, card, onAction);
        lay->addWidget(btn, 0, Qt::AlignCenter);
    }
    return card;
}

inline int availableScrollWidth(const QScrollArea* scroll, int widgetWidth, int minWidth) {
    int hostW = widgetWidth - 62;
    if (scroll && scroll->viewport() && scroll->viewport()->width() > 100) {
        const int vpW = scroll->viewport()->width() - 14;
        hostW = (hostW <= 100) ? vpW : std::min(hostW, vpW);
    }
    return std::max(minWidth, hostW);
}

inline void repolishWidget(QWidget* w) {
    if (!w) return;
    if (auto* st = w->style()) {
        st->unpolish(w);
        st->polish(w);
    }
    w->update();
}

// RAII guard that disables widget updates during bulk layout rebuilds.
struct UpdatesGuard {
    QPointer<QWidget> target;
    bool wasEnabled = false;
    explicit UpdatesGuard(QWidget* w) : target(w), wasEnabled(w && w->updatesEnabled()) {
        if (wasEnabled) target->setUpdatesEnabled(false);
    }
    ~UpdatesGuard() {
        if (wasEnabled && target) target->setUpdatesEnabled(true);
    }
    UpdatesGuard(const UpdatesGuard&) = delete;
    UpdatesGuard& operator=(const UpdatesGuard&) = delete;
};

} // namespace evw
#endif // QT_WIDGETS_LIB
