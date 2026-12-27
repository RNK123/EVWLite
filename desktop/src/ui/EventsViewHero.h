#pragma once

#include "model/EvwModels.h"
#include "ui/Motion.h"
#include "ui/Palette.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"
#include "ui/VectorIcons.h"
#include "ui/Widgets.h"

#include <QColor>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>

namespace evw {

class DismissibleImageLabel : public QLabel {
public:
    explicit DismissibleImageLabel(QDialog* dialog, QWidget* parent = nullptr)
        : QLabel(parent), m_dialog(dialog) {
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("Cliquer pour fermer (Échap)"));
    }

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && m_dialog) {
            m_dialog->accept();
            e->accept();
            return;
        }
        QLabel::mousePressEvent(e);
    }

private:
    QPointer<QDialog> m_dialog;
};

// Aspect-fill cover-cropped broadcast banner with dark legibility vignettes.
class BannerLabel : public QLabel {
public:
    explicit BannerLabel(QWidget* parent = nullptr) : QLabel(parent) {
        setAttribute(Qt::WA_StyledBackground, false);
    }
    void setBannerPixmap(const QPixmap& px) { m_src = px; update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QRectF r = rect();
        constexpr qreal kRadius = 14.0;
        QPainterPath clip;
        clip.addRoundedRect(r, kRadius, kRadius);
        p.setClipPath(clip);
        p.fillRect(r, pal::bgDeep());

        if (!m_src.isNull()) {
            const qreal scale = std::max(r.width() / m_src.width(), r.height() / m_src.height());
            const qreal dw = m_src.width() * scale;
            const qreal dh = m_src.height() * scale;
            p.drawPixmap(QRectF(r.left() + (r.width() - dw) * 0.5,
                                r.top() + (r.height() - dh) * 0.5, dw, dh),
                         m_src, QRectF(m_src.rect()));
        } else {
            QLinearGradient g(r.topLeft(), r.bottomRight());
            g.setColorAt(0.0, QColor(0x0F, 0x20, 0x40));
            g.setColorAt(0.55, pal::bgDeep());
            g.setColorAt(1.0, QColor(0x2E, 0x0B, 0x14));
            p.fillRect(r, g);
        }

        QLinearGradient lr(r.topLeft(), r.topRight());
        lr.setColorAt(0.0, QColor(6, 8, 12, 246));
        lr.setColorAt(0.52, QColor(6, 8, 12, 186));
        lr.setColorAt(1.0, QColor(6, 8, 12, 24));
        p.fillRect(r, lr);

        QLinearGradient bg(r.topLeft(), r.bottomLeft());
        bg.setColorAt(0.30, QColor(6, 8, 12, 0));
        bg.setColorAt(1.0, QColor(6, 8, 12, 232));
        p.fillRect(r, bg);

        p.setClipping(false);
        p.setPen(QPen(pal::borderSpecular(), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);
    }

private:
    QPixmap m_src;
};

inline bool isUpcomingEvent(const EventSummary& ev, qint64 now) {
    return ev.isUpcoming || (ev.startTimeUtcMs > 0 && ev.startTimeUtcMs > now);
}

inline void openExternalUrl(const QString& url) {
    if (!url.isEmpty()) QDesktopServices::openUrl(QUrl(url));
}

inline QFrame* buildUpcomingSpotlightCard(QWidget* parent, const EventSummary& ev, BannerLabel** outPoster, const std::function<void()>& onOpenLive) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("StaticCard"));
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(14, 14, 14, 18);
    cl->setSpacing(14);

    auto* poster = new BannerLabel(card);
    *outPoster = poster;
    poster->setObjectName(QStringLiteral("UpcomingHeroPoster"));
    poster->setMinimumHeight(270);
    auto* pl = new QVBoxLayout(poster);
    pl->setContentsMargins(24, 20, 24, 20);
    pl->setSpacing(8);
    auto* pill = makeCompactPill(QStringLiteral("PROCHAIN ÉVÉNEMENT"),
                                 QStringLiteral("AccentBadge"), poster, 24);
    pl->addWidget(pill, 0, Qt::AlignLeft | Qt::AlignTop);
    pl->addStretch(1);
    auto* pTitle = new QLabel(ev.title, poster);
    pTitle->setObjectName(QStringLiteral("SpotlightTitle"));
    pTitle->setWordWrap(true);
    pl->addWidget(pTitle);
    const QString localDate = ev.startTimeUtcMs > 0 ? formatEventLocalDateTime(ev.startTimeUtcMs) : QString();
    if (!localDate.isEmpty() || !ev.location.isEmpty()) {
        auto* info = new QLabel(QStringList{localDate, ev.location}.join(QStringLiteral("  ·  ")), poster);
        info->setObjectName(QStringLiteral("SpotlightDate"));
        info->setWordWrap(true);
        pl->addWidget(info);
    }
    cl->addWidget(poster);

    auto* infoCard = new QFrame(card);
    infoCard->setObjectName(QStringLiteral("StateCard"));
    auto* il = new QVBoxLayout(infoCard);
    il->setContentsMargins(22, 20, 22, 22);
    il->setSpacing(12);
    auto* head = new QLabel(QStringLiteral("CARTE DES COMBATS À ANNONCER"), infoCard);
    head->setObjectName(QStringLiteral("SectionTitle"));
    il->addWidget(head);
    auto* desc = new QLabel(
        QStringLiteral("La carte complète et les affiches de matchs apparaîtront ici dès leur "
                       "annonce officielle sur evwsports.com."), infoCard);
    desc->setObjectName(QStringLiteral("StateCardSub"));
    desc->setWordWrap(true);
    il->addWidget(desc);

    auto* meta = new QHBoxLayout();
    meta->setSpacing(14);
    if (ev.startTimeUtcMs > 0 && ev.startTimeUtcMs > QDateTime::currentMSecsSinceEpoch()) {
        auto* cd = new motion::CountdownBadge(infoCard);
        cd->setObjectName(QStringLiteral("SpotlightDetailCountdown"));
        cd->setTargetUtcMs(ev.startTimeUtcMs);
        meta->addWidget(cd, 0, Qt::AlignVCenter);
    }
    if (!localDate.isEmpty()) {
        auto* d = new QLabel(localDate, infoCard);
        d->setObjectName(QStringLiteral("GoldLabelLg"));
        meta->addWidget(d, 0, Qt::AlignVCenter);
    }
    if (!ev.location.isEmpty()) {
        meta->addWidget(makeCompactPill(ev.location, QStringLiteral("CountPill"), infoCard, 24),
                        0, Qt::AlignVCenter);
    }
    meta->addStretch(1);
    il->addLayout(meta);

    auto* cta = new QHBoxLayout();
    cta->setSpacing(10);
    auto* ppvBtn = new QPushButton(QStringLiteral("Ouvrir Live / PPV"), infoCard);
    ppvBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    ppvBtn->setCursor(Qt::PointingHandCursor);
    ppvBtn->setIcon(makeVectorIcon(UiIcon::Play, Qt::white, 14));
    ppvBtn->setIconSize(QSize(14, 14));
    QObject::connect(ppvBtn, &QPushButton::clicked, card, [onOpenLive]() { if (onOpenLive) onOpenLive(); });
    cta->addWidget(ppvBtn);

    if (!ev.link.isEmpty()) {
        auto* siteBtn = new QPushButton(QStringLiteral("Site officiel"), infoCard);
        siteBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        siteBtn->setCursor(Qt::PointingHandCursor);
        siteBtn->setIcon(makeVectorIcon(UiIcon::ExternalArrow, pal::text(), 14));
        siteBtn->setIconSize(QSize(14, 14));
        QObject::connect(siteBtn, &QPushButton::clicked, card, [url = ev.link]() { openExternalUrl(url); });
        cta->addWidget(siteBtn);
    }
    if (!ev.ticketsUrl.isEmpty()) {
        auto* ticketsBtn = new QPushButton(QStringLiteral("Billets"), infoCard);
        ticketsBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        ticketsBtn->setCursor(Qt::PointingHandCursor);
        ticketsBtn->setIcon(makeVectorIcon(UiIcon::Ticket, pal::goldSoft(), 14));
        ticketsBtn->setIconSize(QSize(14, 14));
        QObject::connect(ticketsBtn, &QPushButton::clicked, card, [url = ev.ticketsUrl]() { openExternalUrl(url); });
        cta->addWidget(ticketsBtn);
    }
    cta->addStretch(1);
    il->addLayout(cta);
    cl->addWidget(infoCard);

    return card;
}

} // namespace evw
