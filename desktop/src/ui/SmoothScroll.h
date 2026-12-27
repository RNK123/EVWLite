#pragma once

#include <algorithm>
#include <cmath>

namespace evw {

// Pure refresh-rate -> timer interval calculation (240Hz->4ms, 180Hz->5ms, 144Hz->7ms, 120Hz->8ms, 60Hz->16ms).
inline int frameIntervalMsForRefreshRate(double refreshRateHz) {
    const double hz = (std::isfinite(refreshRateHz) && refreshRateHz >= 30.0) ? refreshRateHz : 60.0;
    return std::clamp(static_cast<int>(std::floor(1000.0 / hz + 0.05)), 4, 16);
}

} // namespace evw

#ifdef QT_WIDGETS_LIB
#include <QElapsedTimer>
#include <QEvent>
#include <QGuiApplication>
#include <QObject>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>

namespace evw {

inline int screenFrameIntervalMs(const QWidget* w = nullptr) {
    const QScreen* scr = (w && w->screen()) ? w->screen() : QGuiApplication::primaryScreen();
    const double hz = scr ? scr->refreshRate() : 60.0;
    return frameIntervalMsForRefreshRate(hz);
}

class SmoothScrollFilter : public QObject {
public:
    explicit SmoothScrollFilter(QScrollArea* scroll)
        : QObject(scroll), m_scroll(scroll), m_timer(new QTimer(this)) {
        m_timer->setTimerType(Qt::PreciseTimer);
        m_timer->setInterval(screenFrameIntervalMs(scroll));
        QObject::connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });

        if (auto* sb = m_scroll->verticalScrollBar()) {
            QObject::connect(sb, &QScrollBar::valueChanged, this, [this](int val) {
                if (!m_applying) {
                    m_timer->stop();
                    m_current = static_cast<double>(val);
                    m_target = m_current;
                }
            });
            QObject::connect(sb, &QScrollBar::rangeChanged, this, [this](int minV, int maxV) {
                const double lo = static_cast<double>(minV);
                const double hi = static_cast<double>(maxV);
                m_target = std::clamp(m_target, lo, hi);
                m_current = std::clamp(m_current, lo, hi);
            });
            sb->installEventFilter(this);
        }

        if (auto* vp = m_scroll->viewport()) {
            vp->installEventFilter(this);
        }
        m_scroll->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::Wheel || !m_scroll) {
            return QObject::eventFilter(watched, event);
        }
        auto* we = static_cast<QWheelEvent*>(event);
        const Qt::KeyboardModifiers mods = we->modifiers();
        if (mods.testFlag(Qt::ControlModifier) || mods.testFlag(Qt::ShiftModifier)) {
            return QObject::eventFilter(watched, event);
        }
        // Let native pixel-accurate touchpad gestures pass through untouched
        if (!we->pixelDelta().isNull() && we->phase() != Qt::NoScrollPhase) {
            m_timer->stop();
            if (auto* sb = m_scroll->verticalScrollBar()) {
                m_current = static_cast<double>(sb->value());
                m_target = m_current;
            }
            return false;
        }

        const QPoint angle = we->angleDelta();
        if (angle.y() == 0 || std::abs(angle.x()) > std::abs(angle.y())) {
            return QObject::eventFilter(watched, event);
        }

        auto* sb = m_scroll->verticalScrollBar();
        if (!sb || sb->maximum() <= sb->minimum()) {
            return false;
        }

        constexpr double kPixelsPerNotch = 120.0;
        const double sign = we->inverted() ? 1.0 : -1.0;
        const double deltaPx = sign * (static_cast<double>(angle.y()) / 120.0) * kPixelsPerNotch;

        if (!m_timer->isActive()) {
            m_current = static_cast<double>(sb->value());
            m_target = m_current;
            m_elapsed.start();
            m_lastNsecs = 0;
        }

        const double minV = static_cast<double>(sb->minimum());
        const double maxV = static_cast<double>(sb->maximum());
        m_target = std::clamp(m_target + deltaPx, minV, maxV);

        if (!m_timer->isActive() && std::abs(m_target - m_current) >= 0.5) {
            const int intervalMs = screenFrameIntervalMs(m_scroll);
            if (m_timer->interval() != intervalMs) {
                m_timer->setInterval(intervalMs);
            }
            m_timer->start();
            // Apply an immediate frame-0 micro-step matched to the screen refresh interval for zero latency.
            const double alpha0 = 1.0 - std::exp(-(intervalMs / 1000.0) * 16.0);
            m_current += (m_target - m_current) * alpha0;
            const int nextVal = std::clamp(static_cast<int>(std::lround(m_current)), sb->minimum(), sb->maximum());
            if (nextVal != sb->value()) {
                m_applying = true;
                sb->setValue(nextVal);
                m_applying = false;
            }
        }
        we->accept();
        return true;
    }

private:
    void tick() {
        auto* sb = m_scroll ? m_scroll->verticalScrollBar() : nullptr;
        if (!sb) {
            m_timer->stop();
            return;
        }

        const qint64 nowNsecs = m_elapsed.nsecsElapsed();
        const double dt = std::clamp(static_cast<double>(nowNsecs - m_lastNsecs) / 1e9, 0.001, 0.04);
        m_lastNsecs = nowNsecs;
        constexpr double kDecayRate = 16.0;
        const double alpha = 1.0 - std::exp(-dt * kDecayRate);
        m_current += (m_target - m_current) * alpha;

        if (std::abs(m_target - m_current) < 0.4) {
            m_current = m_target;
            m_timer->stop();
        }

        const int nextVal = std::clamp(static_cast<int>(std::lround(m_current)), sb->minimum(), sb->maximum());
        if (nextVal != sb->value()) {
            m_applying = true;
            sb->setValue(nextVal);
            m_applying = false;
        }
    }

    QPointer<QScrollArea> m_scroll;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_elapsed;
    qint64 m_lastNsecs = 0;
    double m_current = 0.0;
    double m_target = 0.0;
    bool m_applying = false;
};

inline void installSmoothScroll(QScrollArea* scroll) {
    if (!scroll) return;
    new SmoothScrollFilter(scroll);
}

} // namespace evw
#endif // QT_WIDGETS_LIB
