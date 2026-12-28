#pragma once

// Motion primitives: refresh-locked, self-suspending animated widgets.
// Zero idle CPU when hidden. No Q_OBJECT (AUTOMOC-clean), header-only.

#include <algorithm>
#include <cmath>

#include <QColor>
#include <QDateTime>
#include <QElapsedTimer>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QLabel>
#include <QLinearGradient>
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScreen>
#include <QSizePolicy>
#include <QString>
#include <QTimer>
#include <QWidget>

#include "Palette.h"
#include "SmoothScroll.h"
#include "UiFormatters.h"

namespace evw::motion {

// ── Refresh-locked timing ────────────────────────────────────────────────────

inline int refreshIntervalMs(const QWidget* w) {
    const QScreen* scr = (w && w->screen()) ? w->screen() : QGuiApplication::primaryScreen();
    const double hz = scr ? scr->refreshRate() : 60.0;
    return frameIntervalMsForRefreshRate(hz); // 180Hz -> 5ms, 60Hz -> 16ms
}

inline bool isWidgetActive(const QWidget* w) {
    return w && w->isVisible() && w->window() && !w->window()->isMinimized();
}

inline double easeInOut(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// ── ShimmerSkeleton ──────────────────────────────────────────────────────────

class ShimmerSkeleton : public QWidget {
public:
    explicit ShimmerSkeleton(QWidget* parent = nullptr,
                             qreal radius = 14.0,
                             int cycles = 2)
        : QWidget(parent), m_radius(std::max(0.0, radius)), m_cycles(std::max(1, cycles)) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_Hover, false);
        auto* t = new QTimer(this);
        t->setTimerType(Qt::CoarseTimer);
        t->setInterval(refreshIntervalMs(this));
        connect(t, &QTimer::timeout, this, [this, t]() {
            if (!isWidgetActive(this)) { t->stop(); m_haveLast = false; return; }
            const qint64 ns = m_clock.isValid() ? m_clock.nsecsElapsed() : 0;
            const double dt = m_haveLast
                ? std::clamp((ns - m_lastNs) / 1e9, 0.001, 0.1)
                : 0.0;
            m_lastNs = ns;
            m_haveLast = true;
            m_phase += kCyclesPerSec * dt;
            if (m_phase >= 1.0) m_phase = std::fmod(m_phase, 1.0);
            update();
        });
        m_timer = t;
    }

    void setCycles(int c) { m_cycles = std::max(1, c); update(); }
    void setRadius(qreal r) { m_radius = std::max(0.0, r); update(); }

protected:
    void showEvent(QShowEvent* e) override {
        QWidget::showEvent(e);
        m_clock.restart();
        m_haveLast = false;
        syncTimer();
    }
    void hideEvent(QHideEvent* e) override {
        QWidget::hideEvent(e);
        if (m_timer) m_timer->stop(); // zero idle CPU
        m_haveLast = false;
    }
    void changeEvent(QEvent* e) override {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::WindowDeactivate ||
            e->type() == QEvent::WindowActivate ||
            e->type() == QEvent::EnabledChange ||
            e->type() == QEvent::ApplicationStateChange) {
            syncTimer();
        }
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(QPointF(0.5, 0.5), QSizeF(width() - 1.0, height() - 1.0));
        const qreal rad = std::min(m_radius, std::min(width(), height()) * 0.5);

        QPainterPath card;
        card.addRoundedRect(r, rad, rad);
        p.fillPath(card, pal::surfaceAlt());
        p.setPen(QPen(pal::border(), 1.0));
        p.drawPath(card);

        // Shimmer band: moving highlight clipped to the card. Cheap GPU-ish sweep.
        p.setClipPath(card);
        const qreal w = std::max(1.0, static_cast<qreal>(width()));
        const qreal band = w * 0.45;
        const qreal x0 = -band + m_phase * (w + band * 2.0);
        QLinearGradient g(x0, 0.0, x0 + band, 0.0);
        g.setColorAt(0.0, pal::withAlpha(pal::surfaceAlt(), 0));
        g.setColorAt(0.5, pal::withAlpha(pal::surfaceHi(), 200));
        g.setColorAt(1.0, pal::withAlpha(pal::surfaceAlt(), 0));
        p.fillRect(r, g);

        // Placeholder "lines"
        const qreal inset = std::min(18.0, width() * 0.12);
        const qreal lineH = 8.0;
        p.setPen(Qt::NoPen);
        for (int i = 0; i < m_cycles; ++i) {
            const qreal frac = (i == 0) ? 0.55 : 0.85;
            const qreal y = inset + i * (lineH + 10.0);
            if (y + lineH > height() - inset) break;
            p.setBrush(pal::withAlpha(pal::surfaceHi(), 150));
            p.drawRoundedRect(QRectF(inset, y, (width() - inset * 2.0) * frac, lineH),
                              lineH * 0.5, lineH * 0.5);
        }
    }

private:
    void syncTimer() {
        if (!m_timer) return;
        const int iv = refreshIntervalMs(this);
        if (m_timer->interval() != iv) m_timer->setInterval(iv);
        if (isWidgetActive(this)) {
            if (!m_timer->isActive()) {
                m_clock.restart();
                m_haveLast = false;
                m_timer->start();
            }
        } else {
            m_timer->stop();
            m_haveLast = false;
        }
    }

    static constexpr double kCyclesPerSec = 60.0 / 96.0;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;
    bool m_haveLast = false;
    qint64 m_lastNs = 0;
    qreal m_phase = 0.0;
    qreal m_radius = 14.0;
    int m_cycles = 2;
};

// ── LivePulseBadge ───────────────────────────────────────────────────────────

class LivePulseBadge : public QWidget {
public:
    explicit LivePulseBadge(QWidget* parent = nullptr)
        : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setFixedHeight(22);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        QFont f = font();
        f.setBold(true);
        f.setLetterSpacing(QFont::PercentageSpacing, 105);
        setFont(f);
        auto* t = new QTimer(this);
        t->setTimerType(Qt::CoarseTimer);
        t->setInterval(refreshIntervalMs(this));
        connect(t, &QTimer::timeout, this, [this, t]() {
            if (!isWidgetActive(this)) { t->stop(); m_haveLast = false; return; }
            const qint64 ns = m_clock.isValid() ? m_clock.nsecsElapsed() : 0;
            const double dt = m_haveLast
                ? std::clamp((ns - m_lastNs) / 1e9, 0.001, 0.1)
                : 0.0;
            m_lastNs = ns;
            m_haveLast = true;
            m_phase += kCyclesPerSec * dt;
            if (m_phase >= 1.0) m_phase = std::fmod(m_phase, 1.0);
            update();
        });
        m_timer = t;
    }

    QSize sizeHint() const override {
        const qreal dotR = std::max(2.6, 22.0 * 0.14);
        const qreal maxRingR = std::min(22.0 * 0.42, dotR * 2.35);
        const qreal cx = maxRingR + 4.0;
        const qreal textX = cx + maxRingR + 4.0;
        const int textW = fontMetrics().horizontalAdvance(QStringLiteral("LIVE"));
        const int w = static_cast<int>(std::ceil(textX + textW + 10.0));
        return QSize(std::max(64, w), 22);
    }

    QSize minimumSizeHint() const override {
        return sizeHint();
    }

protected:
    void showEvent(QShowEvent* e) override {
        QWidget::showEvent(e);
        m_clock.restart();
        m_haveLast = false;
        syncTimer();
    }
    void hideEvent(QHideEvent* e) override {
        QWidget::hideEvent(e);
        if (m_timer) m_timer->stop();
        m_haveLast = false;
    }
    void changeEvent(QEvent* e) override {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::WindowActivate || e->type() == QEvent::WindowDeactivate ||
            e->type() == QEvent::ApplicationStateChange) syncTimer();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const qreal h = height();
        const QRectF pill(0.0, 0.0, width(), h);
        p.setPen(QPen(pal::withAlpha(pal::west(), 150), 1.0));
        p.setBrush(pal::withAlpha(pal::west(), 34));
        p.drawRoundedRect(pill, h * 0.5, h * 0.5);

        const qreal dotR = std::max(2.6, h * 0.14);
        const qreal maxRingR = std::min(h * 0.42, dotR * 2.35);
        const QPointF c(maxRingR + 4.0, h * 0.5);

        // Expanding ring (bounded strictly inside pill height & before "LIVE" label)
        const qreal e = easeInOut(m_phase);
        const qreal ringR = dotR + e * (maxRingR - dotR);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(pal::withAlpha(pal::westBright(), static_cast<int>(160 * (1.0 - e))), 1.3));
        p.drawEllipse(c, ringR, ringR);

        // Core dot (breathing brightness)
        const int a = static_cast<int>(190 + 65 * (0.5 + 0.5 * std::cos(m_phase * 2.0 * M_PI)));
        p.setPen(Qt::NoPen);
        p.setBrush(pal::withAlpha(pal::westBright(), a));
        p.drawEllipse(c, dotR, dotR);

        const qreal textX = c.x() + maxRingR + 4.0;
        p.setPen(pal::text());
        p.drawText(QRectF(textX, 0.0, std::max(0.0, width() - textX - 6.0), h),
                   Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("LIVE"));
    }

private:
    void syncTimer() {
        if (!m_timer) return;
        const int iv = refreshIntervalMs(this);
        if (m_timer->interval() != iv) m_timer->setInterval(iv);
        if (isWidgetActive(this)) {
            if (!m_timer->isActive()) {
                m_clock.restart();
                m_haveLast = false;
                m_timer->start();
            }
        } else {
            m_timer->stop();
            m_haveLast = false;
        }
    }

    static constexpr double kCyclesPerSec = 1.0;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;
    bool m_haveLast = false;
    qint64 m_lastNs = 0;
    qreal m_phase = 0.0;
};

// ── CountdownBadge ───────────────────────────────────────────────────────────

class CountdownBadge : public QLabel {
public:
    explicit CountdownBadge(QWidget* parent = nullptr) : QLabel(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        auto* t = new QTimer(this);
        t->setTimerType(Qt::CoarseTimer);
        t->setInterval(1000);
        connect(t, &QTimer::timeout, this, [this, t]() {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (!isWidgetActive(this) || m_target <= now) { t->stop(); return; }
            setText(evw::formatCountdown(m_target, now));
        });
        m_timer = t;
    }

    void setTargetUtcMs(qint64 targetUtcMs) {
        m_target = targetUtcMs;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        setText(evw::formatCountdown(m_target, now));
        syncTimer();
    }

protected:
    void showEvent(QShowEvent* e) override { QLabel::showEvent(e); syncTimer(); }
    void hideEvent(QHideEvent* e) override { QLabel::hideEvent(e); if (m_timer) m_timer->stop(); }
    void changeEvent(QEvent* e) override {
        QLabel::changeEvent(e);
        if (e->type() == QEvent::WindowActivate || e->type() == QEvent::WindowDeactivate ||
            e->type() == QEvent::ApplicationStateChange) syncTimer();
    }

private:
    void syncTimer() {
        if (!m_timer) return;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (isWidgetActive(this) && m_target > now) m_timer->start();
        else m_timer->stop(); // expired / live / hidden
    }

    QTimer* m_timer = nullptr;
    qint64 m_target = 0;
};

// ── HoverGlowFilter ──────────────────────────────────────────────────────────

class HoverGlowFilter : public QObject {
public:
    explicit HoverGlowFilter(QWidget* w)
        : QObject(w), m_widget(w), m_rawWidget(w), m_timer(new QTimer(this)) {
        m_clock.start();
        m_timer->setTimerType(Qt::PreciseTimer);
        m_timer->setInterval(refreshIntervalMs(w));
        connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });
        connect(w, &QObject::destroyed, this, [raw = m_rawWidget]() {
            s_glows.remove(raw);
        });
        w->installEventFilter(this);
    }

    ~HoverGlowFilter() override {
        if (m_rawWidget) s_glows.remove(m_rawWidget);
    }

    static qreal glowFor(const QWidget* w) {
        return w ? s_glows.value(w) : 0.0;
    }

    void setSpeed(double progressPerSecond) {
        m_speed = std::max(0.5, std::min(8.0, progressPerSecond));
    }

protected:
    bool eventFilter(QObject* watched, QEvent* e) override {
        if (watched != m_widget) return QObject::eventFilter(watched, e);
        switch (e->type()) {
            case QEvent::Enter: m_goal = 1.0; ensureTimer(); return false;
            case QEvent::Leave: m_goal = 0.0; ensureTimer(); return false;
            case QEvent::Resize:
                if (m_overlay && m_widget) m_overlay->setGeometry(m_widget->rect());
                return false;
            case QEvent::Hide:
                m_goal = 0.0; m_value = 0.0;
                if (m_rawWidget) s_glows.remove(m_rawWidget);
                if (m_overlay) m_overlay->hide();
                if (m_timer) m_timer->stop();
                m_haveLast = false;
                return false;
            default: return QObject::eventFilter(watched, e);
        }
    }

private:
    class GlowOverlay final : public QWidget {
    public:
        explicit GlowOverlay(QWidget* parent) : QWidget(parent) {
            setAttribute(Qt::WA_TransparentForMouseEvents, true);
            setAttribute(Qt::WA_NoSystemBackground, true);
            setAttribute(Qt::WA_TranslucentBackground, true);
            setGeometry(parent->rect());
        }

        void setGlow(qreal g) {
            m_glow = std::clamp(g, 0.0, 1.0);
            if (m_glow > 0.001) {
                if (!isVisible()) {
                    if (parentWidget()) setGeometry(parentWidget()->rect());
                    raise();
                    show();
                }
                update();
            } else if (isVisible()) {
                hide();
            }
        }

    protected:
        void paintEvent(QPaintEvent*) override {
            if (m_glow <= 0.001 || width() < 4 || height() < 4) return;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            const QRectF r = QRectF(rect()).adjusted(0.75, 0.75, -0.75, -0.75);
            const qreal rad = std::min(12.0, std::min(r.width(), r.height()) * 0.25);
            QLinearGradient grad(r.topLeft(), r.bottomRight());
            grad.setColorAt(0.0, pal::withAlpha(pal::eastBright(), static_cast<int>(135 * m_glow)));
            grad.setColorAt(0.5, pal::withAlpha(pal::borderSpecular(), static_cast<int>(90 * m_glow)));
            grad.setColorAt(1.0, pal::withAlpha(pal::westBright(), static_cast<int>(135 * m_glow)));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(grad, 1.25));
            p.drawRoundedRect(r, rad, rad);
        }

    private:
        qreal m_glow = 0.0;
    };

    void ensureOverlay() {
        if (!m_overlay && m_widget) {
            m_overlay = new GlowOverlay(m_widget);
        }
    }

    void ensureTimer() {
        if (!isWidgetActive(m_widget)) {
            if (m_timer) m_timer->stop();
            m_haveLast = false;
            return;
        }
        const int iv = refreshIntervalMs(m_widget);
        if (m_timer->interval() != iv) m_timer->setInterval(iv);
        if (!m_timer->isActive()) {
            m_clock.restart();
            m_haveLast = false;
            m_timer->start();
        }
    }

    void tick() {
        if (!isWidgetActive(m_widget)) {
            m_timer->stop();
            m_haveLast = false;
            return;
        }
        const qint64 ns = m_clock.isValid() ? m_clock.nsecsElapsed() : 0;
        const double dt = m_haveLast
            ? std::clamp((ns - m_lastNs) / 1e9, 0.001, 0.05)
            : 0.016;
        m_lastNs = ns;
        m_haveLast = true;

        const double dir = (m_goal > m_value) ? 1.0 : -1.0;
        m_value = std::clamp(m_value + dir * m_speed * dt, 0.0, 1.0);
        if (m_value > 0.001) {
            s_glows.insert(m_rawWidget, m_value);
            ensureOverlay();
            if (m_overlay) m_overlay->setGlow(m_value);
        } else {
            s_glows.remove(m_rawWidget);
            if (m_overlay) m_overlay->setGlow(0.0);
        }

        if ((m_value <= 0.0 && m_goal <= 0.0) || (m_value >= 1.0 && m_goal >= 1.0)) {
            m_value = m_goal;
            if (m_value <= 0.0 && m_rawWidget) s_glows.remove(m_rawWidget);
            if (m_overlay) m_overlay->setGlow(m_value);
            m_timer->stop(); // no idle repaints
            m_haveLast = false;
        }
    }

    QPointer<QWidget> m_widget;
    const QWidget* m_rawWidget = nullptr;
    QPointer<GlowOverlay> m_overlay;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;
    bool m_haveLast = false;
    qint64 m_lastNs = 0;
    double m_value = 0.0;
    double m_goal = 0.0;
    double m_speed = 6.25; // ~160ms full transition wall time
    inline static QHash<const QWidget*, qreal> s_glows;
};

} // namespace evw::motion
