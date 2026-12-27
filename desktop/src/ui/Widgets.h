#pragma once

// Reusable "Sport dynamique" widgets (header-only, no moc required).

#include "model/EvwModels.h"
#include "ui/ImageUtils.h"
#include "ui/Palette.h"
#include "ui/SmoothScroll.h"
#include "ui/UiUtils.h"

#include <QAbstractButton>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QRegularExpression>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWidget>
#include <algorithm>
#include <cstdlib>
#include <functional>

namespace evw {

// ── Brand mark: italic "EVW" + "LITE", East/West split underline ──
class BrandMark : public QWidget {
public:
    explicit BrandMark(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(116, 34);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        rebuildCache();
    }

protected:
    void changeEvent(QEvent* e) override {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::FontChange) rebuildCache();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        p.setFont(m_evwFont);
        p.setPen(pal::text());
        p.drawText(QPointF(2, 23), QStringLiteral("EVW"));

        p.setFont(m_liteFont);
        p.setPen(pal::muted());
        p.drawText(QPointF(m_evwW + 9, 23), QStringLiteral("LITE"));

        p.setPen(Qt::NoPen);
        p.fillPath(m_leftPath, pal::east());
        p.fillPath(m_rightPath, pal::west());
    }

private:
    void rebuildCache() {
        m_evwFont = font();
        m_evwFont.setPixelSize(22);
        m_evwFont.setWeight(QFont::Black);
        m_evwFont.setItalic(true);
        m_evwFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);
        m_evwW = QFontMetrics(m_evwFont).horizontalAdvance(QStringLiteral("EVW"));

        m_liteFont = m_evwFont;
        m_liteFont.setWeight(QFont::DemiBold);
        m_liteFont.setPixelSize(16);
        m_liteFont.setLetterSpacing(QFont::AbsoluteSpacing, 2.2);

        const qreal y = 28.0;
        const qreal w = m_evwW;
        m_leftPath = QPainterPath();
        m_leftPath.moveTo(4, y);
        m_leftPath.lineTo(4 + w * 0.5, y);
        m_leftPath.lineTo(4 + w * 0.5 - 2, y + 3.2);
        m_leftPath.lineTo(2, y + 3.2);
        m_leftPath.closeSubpath();

        m_rightPath = QPainterPath();
        m_rightPath.moveTo(4 + w * 0.5 + 2, y);
        m_rightPath.lineTo(4 + w, y);
        m_rightPath.lineTo(4 + w - 2, y + 3.2);
        m_rightPath.lineTo(4 + w * 0.5, y + 3.2);
        m_rightPath.closeSubpath();
    }

    QFont m_evwFont;
    QFont m_liteFont;
    int m_evwW = 0;
    QPainterPath m_leftPath;
    QPainterPath m_rightPath;
};

// ── Skewed East→West gradient bar used before section titles ──
class SectionBar : public QWidget {
public:
    explicit SectionBar(QWidget* parent = nullptr, int w = 6, int h = 18) : QWidget(parent) {
        setFixedSize(w + 4, h);
        rebuildCache();
    }

protected:
    void resizeEvent(QResizeEvent* e) override {
        QWidget::resizeEvent(e);
        rebuildCache();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillPath(m_path, m_grad);
    }

private:
    void rebuildCache() {
        const qreal w = width() - 4.0;
        const qreal h = height();
        m_path = QPainterPath();
        m_path.moveTo(4.0, 0);
        m_path.lineTo(4.0 + w, 0);
        m_path.lineTo(w, h);
        m_path.lineTo(0, h);
        m_path.closeSubpath();
        m_grad = QLinearGradient(0, 0, 0, h);
        m_grad.setColorAt(0.0, pal::east());
        m_grad.setColorAt(1.0, pal::west());
    }

    QPainterPath m_path;
    QLinearGradient m_grad;
};

// ── VS badge: split blue / red capsule ──
class VsBadge : public QWidget {
public:
    explicit VsBadge(QWidget* parent = nullptr, int w = 42, int h = 26) : QWidget(parent) {
        setFixedSize(w, h);
        rebuildCache();
    }

protected:
    void resizeEvent(QResizeEvent* e) override {
        QWidget::resizeEvent(e);
        rebuildCache();
    }

    void changeEvent(QEvent* e) override {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::FontChange) rebuildCache();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setClipPath(m_clip);
        p.fillRect(m_rect, pal::west());
        p.fillPath(m_left, pal::east());
        p.setClipping(false);

        p.setPen(QPen(QColor(255, 255, 255, 36), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(m_rect, 5, 5);

        p.setFont(m_font);
        p.setPen(Qt::white);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("VS"));
    }

private:
    void rebuildCache() {
        m_rect = QRectF(0.5, 0.5, width() - 1.0, height() - 1.0);
        m_clip = QPainterPath();
        m_clip.addRoundedRect(m_rect, 5, 5);
        const qreal mid = m_rect.width() * 0.5;
        m_left = QPainterPath();
        m_left.moveTo(m_rect.left(), m_rect.top());
        m_left.lineTo(mid + 4, m_rect.top());
        m_left.lineTo(mid - 4, m_rect.bottom());
        m_left.lineTo(m_rect.left(), m_rect.bottom());
        m_left.closeSubpath();

        m_font = font();
        m_font.setPixelSize(std::max(10, height() / 2));
        m_font.setWeight(QFont::Black);
        m_font.setItalic(true);
    }

    QRectF m_rect;
    QPainterPath m_clip;
    QPainterPath m_left;
    QFont m_font;
};

// ── Animated toggle switch ──
class ToggleSwitch : public QAbstractButton {
public:
    explicit ToggleSwitch(QWidget* parent = nullptr) : QAbstractButton(parent) {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
        setFocusPolicy(Qt::StrongFocus);
        setFixedSize(46, 26);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(150);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_pos = v.toDouble();
            update();
        });
        QObject::connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            m_anim->stop();
            m_anim->setStartValue(m_pos);
            m_anim->setEndValue(on ? 1.0 : 0.0);
            m_anim->start();
        });
    }

    void setCheckedImmediate(bool on) {
        const QSignalBlocker b(this);
        setChecked(on);
        m_pos = on ? 1.0 : 0.0;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r(1.5, 1.5, width() - 3.0, height() - 3.0);
        const qreal rad = r.height() / 2.0;
        QColor track = underMouse() ? QColor(0x24, 0x2D, 0x3E) : pal::surfaceHi();
        if (m_pos > 0.0) {
            const QColor on = underMouse() ? pal::westBright() : pal::west();
            track = QColor::fromRgbF(
                track.redF() + (on.redF() - track.redF()) * m_pos,
                track.greenF() + (on.greenF() - track.greenF()) * m_pos,
                track.blueF() + (on.blueF() - track.blueF()) * m_pos);
        }
        const QColor borderCol = hasFocus()
            ? pal::eastBright()
            : (m_pos > 0.5 ? pal::withAlpha(pal::westBright(), 180) : pal::borderStrong());
        p.setPen(QPen(borderCol, hasFocus() ? 1.5 : 1.0));
        p.setBrush(track);
        p.drawRoundedRect(r, rad, rad);
        const qreal knobD = r.height() - 6.0;
        const qreal x = r.left() + 3.0 + (r.width() - knobD - 6.0) * m_pos;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 55));
        p.drawEllipse(QRectF(x, r.top() + 3.8, knobD, knobD));
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(x, r.top() + 3.0, knobD, knobD));
    }

private:
    QVariantAnimation* m_anim = nullptr;
    qreal m_pos = 0.0;
};

// ── Horizontal scroll area that lets vertical wheel scroll the page ──
class HScrollArea : public QScrollArea {
public:
    explicit HScrollArea(QWidget* parent = nullptr) : QScrollArea(parent) {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);
        viewport()->setAutoFillBackground(false);
        setObjectName(QStringLiteral("CarouselScroll"));
    }

protected:
    void wheelEvent(QWheelEvent* e) override {
        const QPoint a = e->angleDelta();
        const QPoint px = e->pixelDelta();
        const bool horizontal = std::abs(a.x()) > std::abs(a.y()) || std::abs(px.x()) > std::abs(px.y());
        if (!horizontal || e->modifiers().testFlag(Qt::ControlModifier)) {
            e->ignore();
            return;
        }
        QScrollArea::wheelEvent(e);
    }
};

// ── Carousel row: section header (bar + title + count + "Tout voir") + animated arrows ──
class CarouselRow : public QWidget {
public:
    CarouselRow(const QString& title, const QString& countText, QWidget* parent = nullptr)
        : QWidget(parent) {
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(12);

        m_header = new QHBoxLayout();
        m_header->setContentsMargins(0, 0, 0, 0);
        m_header->setSpacing(10);
        m_header->addWidget(new SectionBar(this), 0, Qt::AlignVCenter);
        auto* t = new QLabel(title.toUpper(), this);
        t->setObjectName(QStringLiteral("SectionTitle"));
        m_header->addWidget(t, 0, Qt::AlignVCenter);
        if (!countText.isEmpty()) {
            m_header->addWidget(makeCompactPill(countText, QStringLiteral("CountPill"), this, 22), 0, Qt::AlignVCenter);
        }
        m_header->addStretch(1);

        m_prev = makeArrow(UiIcon::ChevronLeft, QStringLiteral("Précédent"));
        m_next = makeArrow(UiIcon::ChevronRight, QStringLiteral("Suivant"));
        m_header->addWidget(m_prev, 0, Qt::AlignVCenter);
        m_header->addWidget(m_next, 0, Qt::AlignVCenter);
        lay->addLayout(m_header);

        m_scroll = new HScrollArea(this);
        m_content = new QWidget(m_scroll);
        m_content->setAutoFillBackground(false);
        m_content->setObjectName(QStringLiteral("CarouselContent"));
        m_row = new QHBoxLayout(m_content);
        m_row->setContentsMargins(0, 0, 0, 2);
        m_row->setSpacing(14);
        m_row->addStretch(1);
        m_scroll->setWidget(m_content);
        lay->addWidget(m_scroll);

        m_scrollTimer = new QTimer(this);
        m_scrollTimer->setTimerType(Qt::PreciseTimer);
        m_scrollTimer->setInterval(screenFrameIntervalMs(this));
        QObject::connect(m_scrollTimer, &QTimer::timeout, this, [this]() { tickScroll(); });

        QObject::connect(m_prev, &QPushButton::clicked, this, [this]() { page(-1); });
        QObject::connect(m_next, &QPushButton::clicked, this, [this]() { page(+1); });
        auto* sb = m_scroll->horizontalScrollBar();
        QObject::connect(sb, &QScrollBar::rangeChanged, this, [this](int, int) { updateArrows(); });
        QObject::connect(sb, &QScrollBar::valueChanged, this, [this](int val) {
            if (!m_applyingScroll) {
                m_scrollTimer->stop();
                m_scrollCurrent = static_cast<double>(val);
                m_scrollTarget = m_scrollCurrent;
            }
            updateArrows();
        });
        updateArrows();
    }

    // Adds an optional trailing "Tout voir ›" link in the header (before arrows).
    QPushButton* addSeeAll(const QString& text, const std::function<void()>& onClick) {
        auto* btn = new QPushButton(text, this);
        btn->setObjectName(QStringLiteral("SeeAllBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setIcon(makeVectorIcon(UiIcon::ChevronRight, pal::eastBright(), 12));
        btn->setIconSize(QSize(12, 12));
        btn->setLayoutDirection(Qt::RightToLeft);
        QObject::connect(btn, &QPushButton::clicked, this, onClick);
        m_header->insertWidget(m_header->indexOf(m_prev), btn, 0, Qt::AlignVCenter);
        m_header->insertSpacing(m_header->indexOf(m_prev), 6);
        return btn;
    }

    void addCard(QWidget* card) {
        card->setParent(m_content);
        m_row->insertWidget(m_row->count() - 1, card, 0, Qt::AlignTop);
    }

    // Inserts a widget between the header and the scrolling strip.
    void setSubHeader(QWidget* w) {
        auto* lay = qobject_cast<QVBoxLayout*>(layout());
        if (!lay || !w) return;
        w->setParent(this);
        lay->insertWidget(1, w);
        lay->setSpacing(10);
    }

    void finalize() {
        if (!m_scroll || !m_content) return;
        m_content->adjustSize();
        m_scroll->setFixedHeight(m_content->sizeHint().height() + 2);
        updateArrows();
    }

    QWidget* contentParent() const { return m_content; }

private:
    QPushButton* makeArrow(UiIcon icon, const QString& tip) {
        auto* b = new QPushButton(this);
        b->setObjectName(QStringLiteral("ArrowBtn"));
        b->setFixedSize(32, 32);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(tip);
        QIcon ic;
        ic.addPixmap(renderVectorIconPixmap(icon, pal::text(), 15), QIcon::Normal);
        ic.addPixmap(renderVectorIconPixmap(icon, pal::dim(), 15), QIcon::Disabled);
        b->setIcon(ic);
        b->setIconSize(QSize(15, 15));
        return b;
    }

    void page(int dir) {
        if (!m_scroll) return;
        auto* sb = m_scroll->horizontalScrollBar();
        if (!sb || !m_scroll->viewport()) return;
        const int step = std::max(200, static_cast<int>(m_scroll->viewport()->width() * 0.82));
        if (!m_scrollTimer->isActive()) {
            m_scrollCurrent = static_cast<double>(sb->value());
            m_scrollTarget = m_scrollCurrent;
            m_scrollElapsed.start();
            m_scrollLastNsecs = 0;
        }
        m_scrollTarget = std::clamp(m_scrollTarget + dir * step,
                                    static_cast<double>(sb->minimum()),
                                    static_cast<double>(sb->maximum()));
        const int intervalMs = screenFrameIntervalMs(this);
        if (m_scrollTimer->interval() != intervalMs) m_scrollTimer->setInterval(intervalMs);
        if (!m_scrollTimer->isActive() && std::abs(m_scrollTarget - m_scrollCurrent) >= 0.5) {
            m_scrollTimer->start();
        }
    }

    void tickScroll() {
        if (!m_scroll || !isVisible() || (window() && window()->isMinimized())) {
            if (m_scrollTimer) m_scrollTimer->stop();
            return;
        }
        auto* sb = m_scroll->horizontalScrollBar();
        if (!sb) {
            if (m_scrollTimer) m_scrollTimer->stop();
            return;
        }
        const qint64 nowNsecs = m_scrollElapsed.nsecsElapsed();
        double dt;
        if (m_scrollLastNsecs == 0) {
            dt = std::clamp(static_cast<double>(screenFrameIntervalMs(this)) / 1000.0, 0.001, 0.04);
        } else {
            dt = std::clamp(static_cast<double>(nowNsecs - m_scrollLastNsecs) / 1e9, 0.001, 0.04);
        }
        m_scrollLastNsecs = nowNsecs;
        const double alpha = 1.0 - std::exp(-dt * 14.0);
        m_scrollCurrent += (m_scrollTarget - m_scrollCurrent) * alpha;
        if (std::abs(m_scrollTarget - m_scrollCurrent) < 0.5) {
            m_scrollCurrent = m_scrollTarget;
            m_scrollTimer->stop();
        }
        const int nextVal = std::clamp(static_cast<int>(std::lround(m_scrollCurrent)), sb->minimum(), sb->maximum());
        if (nextVal != sb->value()) {
            m_applyingScroll = true;
            sb->setValue(nextVal);
            m_applyingScroll = false;
        }
    }

    void updateArrows() {
        if (!m_scroll) return;
        auto* sb = m_scroll->horizontalScrollBar();
        if (!sb) return;
        const bool scrollable = sb->maximum() > sb->minimum();
        m_prev->setVisible(scrollable);
        m_next->setVisible(scrollable);
        m_prev->setEnabled(sb->value() > sb->minimum());
        m_next->setEnabled(sb->value() < sb->maximum());
    }

    QHBoxLayout* m_header = nullptr;
    QPushButton* m_prev = nullptr;
    QPushButton* m_next = nullptr;
    QPointer<HScrollArea> m_scroll;
    QWidget* m_content = nullptr;
    QHBoxLayout* m_row = nullptr;
    QTimer* m_scrollTimer = nullptr;
    QElapsedTimer m_scrollElapsed;
    qint64 m_scrollLastNsecs = 0;
    double m_scrollCurrent = 0.0;
    double m_scrollTarget = 0.0;
    bool m_applyingScroll = false;
};

// ── Section header (bar + uppercase italic title + optional count) for vertical pages ──
inline QHBoxLayout* makeSectionHeader(const QString& title, const QString& countText, QWidget* parent) {
    auto* h = new QHBoxLayout();
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(10);
    h->addWidget(new SectionBar(parent), 0, Qt::AlignVCenter);
    auto* t = new QLabel(title.toUpper(), parent);
    t->setObjectName(QStringLiteral("SectionTitle"));
    t->setWordWrap(true);
    h->addWidget(t, 0, Qt::AlignVCenter);
    if (!countText.isEmpty()) {
        h->addWidget(makeCompactPill(countText, QStringLiteral("CountPill"), parent, 22), 0, Qt::AlignVCenter);
    }
    return h;
}

// ── Fight-card tier helpers (Main Card / Extended Pass / Preliminaries) ──
inline const char* tierPropertyValue(MatchTier t) {
    switch (t) {
    case MatchTier::Main: return "main";
    case MatchTier::Extended: return "extended";
    case MatchTier::Prelim: return "prelim";
    default: return "other";
    }
}

// Group header used on the fight card page: bar + tier title + access badge + count, access line below.
inline QWidget* makeTierHeader(MatchTier tier, int count, QWidget* parent) {
    const char* tierProp = tierPropertyValue(tier);
    auto* w = new QWidget(parent);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 14, 0, 4);
    v->setSpacing(4);
    auto* h = new QHBoxLayout();
    h->setSpacing(10);
    auto* bar = new QFrame(w);
    bar->setObjectName(QStringLiteral("TierBar"));
    bar->setProperty("tier", QLatin1String(tierProp));
    bar->setFixedSize(5, 22);
    auto* t = new QLabel(matchTierLabel(tier).toUpper(), w);
    t->setObjectName(QStringLiteral("TierHeaderTitle"));
    h->addWidget(bar, 0, Qt::AlignVCenter);
    h->addWidget(t, 0, Qt::AlignVCenter);
    h->addWidget(makeCompactPill(QStringLiteral("%1 %2").arg(count).arg(count > 1 ? QStringLiteral("combats") : QStringLiteral("combat")),
                                 QStringLiteral("CountPill"), w, 22), 0, Qt::AlignVCenter);
    h->addStretch(1);
    v->addLayout(h);
    const QString access = matchTierAccess(tier);
    if (!access.isEmpty()) {
        auto* a = new QLabel(access, w);
        a->setObjectName(QStringLiteral("TierHeaderAccess"));
        a->setProperty("tier", QLatin1String(tierProp));
        v->addWidget(a);
    }
    return w;
}

// Small tier pill to overlay on a poster (top-left).
inline void addTierOverlay(QLabel* poster, MatchTier tier) {
    const QString txt = matchTierShortBadge(tier);
    if (txt.isEmpty()) return;
    auto* ov = new QVBoxLayout(poster);
    ov->setContentsMargins(8, 8, 8, 8);
    auto* pill = makeCompactPill(txt, tier == MatchTier::Main ? QStringLiteral("LiveOverlayBadge")
                                      : tier == MatchTier::Extended ? QStringLiteral("UpcomingOverlayBadge")
                                                                    : QStringLiteral("EastSolidBadge"),
                                 poster, 20);
    ov->addWidget(pill, 0, Qt::AlignLeft | Qt::AlignTop);
    ov->addStretch(1);
}

// First number found in a title ("East vs West 28 - Main Card" → 28, "EVW28" → 28), -1 if none.
inline int eventNumberIn(const QString& text) {
    static const QRegularExpression re(QStringLiteral("(\\d{1,3})"));
    const auto m = re.match(text);
    return m.hasMatch() ? m.captured(1).toInt() : -1;
}

// ── Page header: big title + optional subtitle ──
inline QWidget* makePageHeader(const QString& title, const QString& subtitle, QWidget* parent, QLabel** countOut = nullptr) {
    auto* w = new QWidget(parent);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    auto* row = new QHBoxLayout();
    row->setSpacing(10);
    auto* t = new QLabel(title, w);
    t->setObjectName(QStringLiteral("PageTitle"));
    row->addWidget(t, 0, Qt::AlignVCenter);
    if (countOut) {
        *countOut = makeCompactPill(QString(), QStringLiteral("CountPill"), w, 24);
        (*countOut)->setVisible(false);
        row->addWidget(*countOut, 0, Qt::AlignVCenter);
    }
    row->addStretch(1);
    v->addLayout(row);
    if (!subtitle.isEmpty()) {
        auto* s = new QLabel(subtitle, w);
        s->setObjectName(QStringLiteral("PageSubtitle"));
        s->setWordWrap(true);
        v->addWidget(s);
    }
    return w;
}

// ── Hero banner: cover image + cinematic gradients; children laid out on top ──
class HeroBanner : public QWidget {
public:
    explicit HeroBanner(QWidget* parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_StyledBackground, false);
    }

    void setPixmap(const QPixmap& px) {
        m_src = px;
        m_scaled = QPixmap();
        m_scaledTarget = QSize();
        update();
    }

    std::function<void()> onClick;

protected:
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && onClick && rect().contains(e->position().toPoint())) {
            onClick();
            e->accept();
            return;
        }
        QWidget::mouseReleaseEvent(e);
    }

    void resizeEvent(QResizeEvent* e) override {
        m_scaled = QPixmap();
        m_scaledTarget = QSize();
        QWidget::resizeEvent(e);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QRectF r = rect();
        constexpr qreal kRadius = 16.0;
        QPainterPath clip;
        clip.addRoundedRect(r, kRadius, kRadius);
        p.setClipPath(clip);

        if (!m_src.isNull()) {
            if (m_scaled.isNull() || m_scaledTarget != size()) {
                m_scaled = roundedRectPixmap(m_src, size(), 0);
                m_scaledTarget = size();
            }
            p.drawPixmap(r.toRect(), m_scaled);
        } else {
            p.drawPixmap(r.toRect(), createEvwPlaceholderPixmap(size(), 0));
        }

        // Left-to-right legibility gradient
        QLinearGradient lg(r.topLeft(), r.topRight());
        lg.setColorAt(0.0, QColor(6, 8, 12, 248));
        lg.setColorAt(0.40, QColor(6, 8, 12, 206));
        lg.setColorAt(0.74, QColor(6, 8, 12, 46));
        lg.setColorAt(1.0, QColor(6, 8, 12, 0));
        p.fillRect(r, lg);
        // Bottom fade
        QLinearGradient bg(r.topLeft(), r.bottomLeft());
        bg.setColorAt(0.52, QColor(6, 8, 12, 0));
        bg.setColorAt(1.0, QColor(6, 8, 12, 226));
        p.fillRect(r, bg);

        // East → West signature stripe along the bottom edge (clipped to the rounded card)
        p.fillRect(QRectF(r.left(), r.bottom() - 4.0, r.width(), 4.0), pal::brandGradient(r.bottomLeft(), r.bottomRight()));
        p.setClipping(false);

        p.setPen(QPen(QColor(255, 255, 255, 22), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);
    }

private:
    QPixmap m_src;
    QPixmap m_scaled;
    QSize m_scaledTarget;
};

} // namespace evw
