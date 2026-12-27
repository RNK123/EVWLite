#include "ui/PlayerControlBar.h"
#include "ui/Motion.h"
#include "ui/Palette.h"
#include "ui/UiUtils.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QEnterEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace evw {

namespace {
constexpr double kSeekSidePad = 8.0;
constexpr double kVolSidePad = 6.0;

int sliderValueForX(const QSlider* slider, double x, double pad) {
    const double usable = std::max(1.0, static_cast<double>(slider->width()) - 2.0 * pad);
    const double ratio = std::clamp((x - pad) / usable, 0.0, 1.0);
    return static_cast<int>(std::lround(slider->minimum() + ratio * (slider->maximum() - slider->minimum())));
}
} // namespace

SeekSlider::SeekSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
    setRange(0, 1000);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(22);
}

int SeekSlider::valueForX(double x) const {
    return sliderValueForX(this, x, kSeekSidePad);
}

void SeekSlider::paintEvent(QPaintEvent* /*e*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double w = static_cast<double>(width());
    const double h = static_cast<double>(height());
    const double left = kSeekSidePad;
    const double right = std::max(left + 1.0, w - kSeekSidePad);
    const double trackW = right - left;
    const bool active = m_hovered || m_dragging;
    const double trackH = active ? 6.5 : 4.0;
    const double cy = h * 0.5;
    const double trackY = cy - trackH * 0.5;
    const double trackR = trackH * 0.5;

    const double span = std::max(1.0, static_cast<double>(maximum() - minimum()));
    const double progress = std::clamp(static_cast<double>(value() - minimum()) / span, 0.0, 1.0);
    const double fillW = trackW * progress;

    // Base track
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, active ? 56 : 46));
    p.drawRoundedRect(QRectF(left, trackY, trackW, trackH), trackR, trackR);

    // Hover preview ghost fill (forwards bar & backwards seek marker)
    if (m_hovered && !m_dragging && m_hoverRatio >= 0.0) {
        const double hoverW = trackW * std::clamp(m_hoverRatio, 0.0, 1.0);
        if (hoverW > fillW) {
            p.setBrush(QColor(255, 255, 255, 62));
            p.drawRoundedRect(QRectF(left, trackY, hoverW, trackH), trackR, trackR);
        }
    }

    // Signature East → West gradient fill (gradient spans the full track)
    if (fillW > 0.5) {
        QLinearGradient grad(left, cy, right, cy);
        grad.setColorAt(0.0, QColor(0x1E, 0x6B, 0xFF));
        grad.setColorAt(1.0, QColor(0xE8, 0x11, 0x2D));
        p.setBrush(grad);
        p.drawRoundedRect(QRectF(left, trackY, fillW, trackH), trackR, trackR);
    }

    // Backwards hover preview ghost marker drawn above the filled portion
    if (m_hovered && !m_dragging && m_hoverRatio >= 0.0) {
        const double hoverW = trackW * std::clamp(m_hoverRatio, 0.0, 1.0);
        if (hoverW < fillW) {
            p.setBrush(QColor(0, 0, 0, 88));
            p.drawRoundedRect(QRectF(left + hoverW, trackY, fillW - hoverW, trackH), trackR, trackR);
            p.setBrush(QColor(255, 255, 255, 210));
            p.drawRoundedRect(QRectF(left + hoverW - 1.5, trackY - 2.0, 3.0, trackH + 4.0), 1.5, 1.5);
        }
    }

    // White handle with soft halo on hover/drag
    const double thumbX = left + fillW;
    if (active) {
        p.setBrush(QColor(255, 255, 255, m_dragging ? 70 : 46));
        p.drawEllipse(QPointF(thumbX, cy), m_dragging ? 11.0 : 9.5, m_dragging ? 11.0 : 9.5);
    }
    const double thumbR = m_dragging ? 7.4 : (m_hovered ? 6.6 : 5.0);
    p.setBrush(QColor(0xFF, 0xFF, 0xFF));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(thumbX, cy), thumbR, thumbR);
}

void SeekSlider::enterEvent(QEnterEvent* e) {
    m_hovered = true;
    update();
    QSlider::enterEvent(e);
}

void SeekSlider::leaveEvent(QEvent* e) {
    m_hovered = false;
    m_hoverRatio = -1.0;
    m_lastHoverX = -1;
    m_lastHoverSec = -1;
    if (!m_dragging) {
        emit hoverPreviewChanged(false, 0, 0.0);
    }
    update();
    QSlider::leaveEvent(e);
}

void SeekSlider::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && width() > 0) {
        m_dragging = true;
        emit draggingChanged(true);
        const int val = valueForX(e->position().x());
        setValue(val);
        emit previewValueChanged(val);
        if (m_duration > 0.0) {
            const double sec = (static_cast<double>(val - minimum()) / std::max(1, maximum() - minimum())) * m_duration;
            emit hoverPreviewChanged(true, static_cast<int>(std::lround(e->position().x())), sec);
        }
        update();
        e->accept();
        return;
    }
    QSlider::mousePressEvent(e);
}

void SeekSlider::mouseMoveEvent(QMouseEvent* e) {
    if (m_dragging && !(e->buttons() & Qt::LeftButton)) {
        m_dragging = false;
        emit draggingChanged(false);
    }
    const double usable = std::max(1.0, static_cast<double>(width()) - 2.0 * kSeekSidePad);
    m_hoverRatio = std::clamp((e->position().x() - kSeekSidePad) / usable, 0.0, 1.0);
    bool changed = false;
    if (m_dragging && width() > 0) {
        const int val = valueForX(e->position().x());
        if (val != value()) {
            setValue(val);
            emit previewValueChanged(val);
            changed = true;
        }
    }
    if (m_duration > 0.0 && width() > 0) {
        const int hoverX = static_cast<int>(std::lround(e->position().x()));
        const double sec = m_hoverRatio * m_duration;
        const qint64 secInt = static_cast<qint64>(std::lround(sec));
        if (hoverX != m_lastHoverX || secInt != m_lastHoverSec) {
            m_lastHoverX = hoverX;
            m_lastHoverSec = secInt;
            emit hoverPreviewChanged(true, hoverX, sec);
            changed = true;
        }
    }
    if (changed) update();
    QSlider::mouseMoveEvent(e);
}

void SeekSlider::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        emit draggingChanged(false);
        emit seekCommitted(value());
        if (!rect().contains(e->position().toPoint())) {
            m_hovered = false;
            m_hoverRatio = -1.0;
            m_lastHoverX = -1;
            m_lastHoverSec = -1;
            emit hoverPreviewChanged(false, 0, 0.0);
        }
        update();
        e->accept();
        return;
    }
    QSlider::mouseReleaseEvent(e);
}

VolumeSlider::VolumeSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
    setRange(0, 100);
    setValue(100);
    setFixedSize(74, 22);
    setCursor(Qt::PointingHandCursor);
}

int VolumeSlider::valueForX(double x) const {
    return sliderValueForX(this, x, kVolSidePad);
}

void VolumeSlider::paintEvent(QPaintEvent* /*e*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double w = static_cast<double>(width());
    const double h = static_cast<double>(height());
    const double left = kVolSidePad;
    const double right = std::max(left + 1.0, w - kVolSidePad);
    const double trackW = right - left;
    const bool active = m_hovered || m_dragging;
    const double trackH = active ? 5.0 : 3.8;
    const double cy = h * 0.5;
    const double trackY = cy - trackH * 0.5;
    const double trackR = trackH * 0.5;

    const double span = std::max(1.0, static_cast<double>(maximum() - minimum()));
    const double ratio = std::clamp(static_cast<double>(value() - minimum()) / span, 0.0, 1.0);
    const double fillW = trackW * ratio;

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, active ? 62 : 48));
    p.drawRoundedRect(QRectF(left, trackY, trackW, trackH), trackR, trackR);

    if (fillW > 0.5) {
        p.setBrush(QColor(0xFF, 0xFF, 0xFF));
        p.drawRoundedRect(QRectF(left, trackY, fillW, trackH), trackR, trackR);
    }

    const double thumbX = left + fillW;
    if (active) {
        p.setBrush(QColor(255, 255, 255, 50));
        p.drawEllipse(QPointF(thumbX, cy), 8.5, 8.5);
    }
    const double thumbR = active ? 5.8 : 4.6;
    p.setBrush(QColor(0xFF, 0xFF, 0xFF));
    p.setPen(ratio > 0.005 ? Qt::NoPen : QPen(QColor(0x5C, 0x66, 0x78), 1.5));
    p.drawEllipse(QPointF(thumbX, cy), thumbR, thumbR);
}

void VolumeSlider::enterEvent(QEnterEvent* e) {
    m_hovered = true;
    update();
    QSlider::enterEvent(e);
}

void VolumeSlider::leaveEvent(QEvent* e) {
    m_hovered = false;
    update();
    QSlider::leaveEvent(e);
}

void VolumeSlider::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && width() > 0) {
        m_dragging = true;
        emit draggingChanged(true);
        setValue(valueForX(e->position().x()));
        update();
        e->accept();
        return;
    }
    QSlider::mousePressEvent(e);
}

void VolumeSlider::mouseMoveEvent(QMouseEvent* e) {
    if (m_dragging && !(e->buttons() & Qt::LeftButton)) {
        m_dragging = false;
        emit draggingChanged(false);
        update();
    }
    if (m_dragging && width() > 0) {
        setValue(valueForX(e->position().x()));
        update();
        e->accept();
        return;
    }
    QSlider::mouseMoveEvent(e);
}

void VolumeSlider::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        emit draggingChanged(false);
        update();
        e->accept();
        return;
    }
    QSlider::mouseReleaseEvent(e);
}

void VolumeSlider::wheelEvent(QWheelEvent* e) {
    const int delta = (e->angleDelta().y() > 0) ? 5 : -5;
    setValue(std::clamp(value() + delta, minimum(), maximum()));
    e->accept();
}

PlayerControlBar::PlayerControlBar(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("PlayerBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumWidth(0);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Optional Error Banner ──
    m_errorRow = new QWidget(this);
    m_errorRow->setObjectName(QStringLiteral("ErrorBanner"));
    m_errorRow->setAttribute(Qt::WA_StyledBackground, true);
    auto* erl = new QHBoxLayout(m_errorRow);
    erl->setContentsMargins(18, 7, 18, 7);
    erl->setSpacing(8);
    auto* errIcon = new QLabel(m_errorRow);
    errIcon->setObjectName(QStringLiteral("AvatarLabel"));
    errIcon->setFixedSize(16, 16);
    errIcon->setPixmap(renderVectorIconPixmap(UiIcon::ErrorCircle, QColor(0xFF, 0x8A, 0x96), 16));
    m_errorLabel = new QLabel(m_errorRow);
    m_errorLabel->setObjectName(QStringLiteral("ErrorBannerText"));
    erl->addWidget(errIcon);
    erl->addWidget(m_errorLabel, 1);
    m_errorRow->setVisible(false);
    root->addWidget(m_errorRow);

    // ── Transparent Hover-Preview Strip (hosts floating timestamp pill above scrubber) ──
    m_previewStrip = new QWidget(this);
    m_previewStrip->setFixedHeight(26);
    m_previewStrip->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_hoverTimePill = new QLabel(m_previewStrip);
    m_hoverTimePill->setObjectName(QStringLiteral("SeekPreviewPill"));
    m_hoverTimePill->setAlignment(Qt::AlignCenter);
    m_hoverTimePill->setVisible(false);
    root->addWidget(m_previewStrip);

    // ── Row 1: Full-width Cinema Scrubber ──
    auto* seekRow = new QHBoxLayout();
    seekRow->setContentsMargins(18, 0, 18, 2);
    m_seekSlider = new SeekSlider(this);
    seekRow->addWidget(m_seekSlider, 1);
    root->addLayout(seekRow);

    // ── Row 2: Sleek Broadcast Transport Bar (3-column symmetric layout) ──
    auto* row = new QGridLayout();
    row->setContentsMargins(22, 4, 22, 16);
    row->setHorizontalSpacing(12);
    row->setVerticalSpacing(0);

    m_playPauseBtn = new QPushButton(this);
    m_playPauseBtn->setObjectName(QStringLiteral("PlayCircleBtn"));
    m_playPauseBtn->setIcon(makeVectorIcon(UiIcon::Play, QColor(0xFF, 0xFF, 0xFF), 19));
    m_playPauseBtn->setIconSize(QSize(19, 19));
    m_playPauseBtn->setToolTip(QStringLiteral("Lecture / Pause (Espace)"));

    m_rew30Btn = new QPushButton(QStringLiteral("−30s"), this);
    m_rew10Btn = new QPushButton(QStringLiteral("−10s"), this);
    m_rew5Btn = new QPushButton(QStringLiteral("−5s"), this);
    m_fwd5Btn = new QPushButton(QStringLiteral("+5s"), this);
    m_fwd10Btn = new QPushButton(QStringLiteral("+10s"), this);
    m_fwd30Btn = new QPushButton(QStringLiteral("+30s"), this);
    m_rew30Btn->setToolTip(QStringLiteral("Reculer de 30 s"));
    m_rew10Btn->setToolTip(QStringLiteral("Reculer de 10 s (J)"));
    m_rew5Btn->setToolTip(QStringLiteral("Reculer de 5 s (←)"));
    m_fwd5Btn->setToolTip(QStringLiteral("Avancer de 5 s (→)"));
    m_fwd10Btn->setToolTip(QStringLiteral("Avancer de 10 s (L)"));
    m_fwd30Btn->setToolTip(QStringLiteral("Avancer de 30 s"));

    for (auto* b : {m_rew30Btn, m_rew10Btn, m_rew5Btn, m_fwd5Btn, m_fwd10Btn, m_fwd30Btn}) {
        b->setObjectName(QStringLiteral("PlayerSkipBtn"));
        b->setFixedHeight(32);
    }
    m_rew30Btn->setVisible(false);
    m_fwd30Btn->setVisible(false);

    // Translucent volume capsule
    auto* volCluster = new QFrame(this);
    volCluster->setObjectName(QStringLiteral("VolumeCluster"));
    volCluster->setFixedHeight(34);
    auto* volLay = new QHBoxLayout(volCluster);
    volLay->setContentsMargins(3, 0, 8, 0);
    volLay->setSpacing(4);

    m_muteBtn = new QPushButton(volCluster);
    m_muteBtn->setObjectName(QStringLiteral("PlayerIconBtn"));
    m_muteBtn->setIcon(makeVectorIcon(UiIcon::VolumeOn, QColor(0xFF, 0xFF, 0xFF), 16));
    m_muteBtn->setIconSize(QSize(16, 16));
    m_muteBtn->setFixedSize(30, 30);
    m_muteBtn->setToolTip(QStringLiteral("Muet (M)"));

    m_volSlider = new VolumeSlider(volCluster);
    m_volSlider->setToolTip(QStringLiteral("Volume (molette supportée)"));

    volLay->addWidget(m_muteBtn, 0, Qt::AlignVCenter);
    volLay->addWidget(m_volSlider, 0, Qt::AlignVCenter);

    // Dual-tone timestamp (bright elapsed / muted total)
    auto* timeRow = new QHBoxLayout();
    timeRow->setContentsMargins(0, 0, 0, 0);
    timeRow->setSpacing(0);
    m_timeCurrentLbl = new QLabel(QStringLiteral("0:00"), this);
    m_timeCurrentLbl->setObjectName(QStringLiteral("TimeLabel"));
    m_timeTotalLbl = new QLabel(QStringLiteral(" / 0:00"), this);
    m_timeTotalLbl->setObjectName(QStringLiteral("TimeTotalLabel"));
    timeRow->addWidget(m_timeCurrentLbl, 0, Qt::AlignVCenter);
    timeRow->addWidget(m_timeTotalLbl, 0, Qt::AlignVCenter);

    m_bufferingBadge = makeCompactPill(QStringLiteral("Chargement…"), QStringLiteral("BufferingBadge"), this, 24);
    m_bufferingBadge->setVisible(false);

    m_livePulse = new motion::LivePulseBadge(this);
    m_livePulse->setVisible(false);

    m_jumpLiveBtn = new QPushButton(QStringLiteral("EN DIRECT"), this);
    m_jumpLiveBtn->setObjectName(QStringLiteral("LivePillBtn"));
    m_jumpLiveBtn->setFixedHeight(26);
    m_jumpLiveBtn->setToolTip(QStringLiteral("Revenir au direct"));
    m_jumpLiveBtn->setVisible(false);

    m_resBadge = makeCompactPill(QString(), QStringLiteral("PlayerMetaPill"), this, 26);
    m_resBadge->setVisible(false);

    m_speedCombo = new EvwComboBox(this);
    m_speedCombo->setObjectName(QStringLiteral("SpeedCombo"));
    m_speedCombo->addItems({
        QStringLiteral("0.5x"), QStringLiteral("0.75x"), QStringLiteral("1x"),
        QStringLiteral("1.25x"), QStringLiteral("1.5x"), QStringLiteral("2x")
    });
    m_speedCombo->setCurrentIndex(2);
    m_speedCombo->setFixedWidth(70);
    m_speedCombo->setFixedHeight(30);
    m_speedCombo->setToolTip(QStringLiteral("Vitesse de lecture (< / >)"));
    m_speedCombo->setCursor(Qt::PointingHandCursor);

    m_fsBtn = new QPushButton(this);
    m_fsBtn->setObjectName(QStringLiteral("PlayerIconBtn"));
    m_fsBtn->setIcon(makeVectorIcon(UiIcon::FullscreenEnter, QColor(0xFF, 0xFF, 0xFF), 16));
    m_fsBtn->setIconSize(QSize(16, 16));
    m_fsBtn->setFixedSize(34, 34);
    m_fsBtn->setToolTip(QStringLiteral("Plein écran (F11)"));

    for (auto* b : {m_playPauseBtn, m_rew30Btn, m_rew10Btn, m_rew5Btn,
                    m_fwd5Btn, m_fwd10Btn, m_fwd30Btn, m_jumpLiveBtn, m_muteBtn, m_fsBtn}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
    }
    m_seekSlider->setFocusPolicy(Qt::NoFocus);
    m_volSlider->setFocusPolicy(Qt::NoFocus);
    m_speedCombo->setFocusPolicy(Qt::NoFocus);

    auto* leftRow = new QHBoxLayout();
    leftRow->setContentsMargins(0, 0, 0, 0);
    leftRow->setSpacing(6);
    leftRow->addWidget(volCluster, 0, Qt::AlignVCenter);
    leftRow->addSpacing(6);
    leftRow->addLayout(timeRow);
    leftRow->addWidget(m_bufferingBadge, 0, Qt::AlignVCenter);
    leftRow->addWidget(m_livePulse, 0, Qt::AlignVCenter);
    leftRow->addWidget(m_jumpLiveBtn, 0, Qt::AlignVCenter);
    leftRow->addStretch(1);

    auto* transportRow = new QHBoxLayout();
    transportRow->setContentsMargins(0, 0, 0, 0);
    transportRow->setSpacing(4);
    transportRow->addWidget(m_rew30Btn, 0, Qt::AlignVCenter);
    transportRow->addWidget(m_rew10Btn, 0, Qt::AlignVCenter);
    transportRow->addWidget(m_rew5Btn, 0, Qt::AlignVCenter);
    transportRow->addSpacing(6);
    transportRow->addWidget(m_playPauseBtn, 0, Qt::AlignVCenter);
    transportRow->addSpacing(6);
    transportRow->addWidget(m_fwd5Btn, 0, Qt::AlignVCenter);
    transportRow->addWidget(m_fwd10Btn, 0, Qt::AlignVCenter);
    transportRow->addWidget(m_fwd30Btn, 0, Qt::AlignVCenter);

    auto* rightRow = new QHBoxLayout();
    rightRow->setContentsMargins(0, 0, 0, 0);
    rightRow->setSpacing(6);
    rightRow->addStretch(1);
    rightRow->addWidget(m_resBadge, 0, Qt::AlignVCenter);
    rightRow->addWidget(m_speedCombo, 0, Qt::AlignVCenter);
    rightRow->addWidget(m_fsBtn, 0, Qt::AlignVCenter);

    row->addLayout(leftRow, 0, 0);
    row->addLayout(transportRow, 0, 1, Qt::AlignCenter);
    row->addLayout(rightRow, 0, 2);
    row->setColumnStretch(0, 1);
    row->setColumnStretch(1, 0);
    row->setColumnStretch(2, 1);
    root->setSizeConstraint(QLayout::SetNoConstraint);
    root->addLayout(row);

    connect(m_playPauseBtn, &QPushButton::clicked, this, &PlayerControlBar::playPauseClicked);
    connect(m_rew30Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(-30.0); });
    connect(m_rew10Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(-10.0); });
    connect(m_rew5Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(-5.0); });
    connect(m_fwd5Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(5.0); });
    connect(m_fwd10Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(10.0); });
    connect(m_fwd30Btn, &QPushButton::clicked, this, [this]() { emit seekByRequested(30.0); });
    connect(m_seekSlider, &SeekSlider::draggingChanged, this, [this](bool d) { m_isScrubbing = d; });
    connect(m_seekSlider, &SeekSlider::previewValueChanged, this, [this](int val) {
        if (m_duration > 0.0) {
            updateTimeLabels((val / 1000.0) * m_duration, m_duration, false);
        }
    });
    connect(m_seekSlider, &SeekSlider::hoverPreviewChanged, this, &PlayerControlBar::updateHoverPill);
    connect(m_seekSlider, &SeekSlider::seekCommitted, this, [this](int val) {
        if (m_duration > 0.0) emit seekToRequested((val / 1000.0) * m_duration);
    });
    connect(m_jumpLiveBtn, &QPushButton::clicked, this, &PlayerControlBar::jumpLiveClicked);
    connect(m_muteBtn, &QPushButton::clicked, this, &PlayerControlBar::toggleMuteClicked);
    connect(m_volSlider, &QSlider::valueChanged, this, [this](int val) { emit volumeChanged(val / 100.0); });
    connect(m_speedCombo, &QComboBox::currentTextChanged, this, [this](const QString& txt) {
        QString n = txt;
        n.remove(QLatin1Char('x'));
        emit rateChanged(n.toDouble());
    });
    connect(m_fsBtn, &QPushButton::clicked, this, &PlayerControlBar::fullscreenClicked);
}

QSize PlayerControlBar::minimumSizeHint() const {
    return QSize(0, QWidget::minimumSizeHint().height());
}

void PlayerControlBar::updateSkipButtonVisibility(int w) {
    const bool show30 = (w >= 820);
    const bool show10 = (w >= 640);
    if (m_rew30Btn && m_rew30Btn->isVisible() != show30) m_rew30Btn->setVisible(show30);
    if (m_fwd30Btn && m_fwd30Btn->isVisible() != show30) m_fwd30Btn->setVisible(show30);
    if (m_rew10Btn && m_rew10Btn->isVisible() != show10) m_rew10Btn->setVisible(show10);
    if (m_fwd10Btn && m_fwd10Btn->isVisible() != show10) m_fwd10Btn->setVisible(show10);
}

void PlayerControlBar::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateSkipButtonVisibility(event->size().width());
}

void PlayerControlBar::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updateSkipButtonVisibility(width());
}

void PlayerControlBar::updateTimeLabels(double currentSec, double durationSec, bool isLive) {
    if (isLive) {
        if (m_timeCurrentLbl->text() != QLatin1String("DIRECT")) {
            m_timeCurrentLbl->setText(QStringLiteral("DIRECT"));
        }
        if (m_timeTotalLbl->isVisible()) m_timeTotalLbl->setVisible(false);
    } else {
        const QString curText = formatPlaybackTime(currentSec);
        if (m_timeCurrentLbl->text() != curText) {
            m_timeCurrentLbl->setText(curText);
        }
        const QString totalText = QStringLiteral(" / %1").arg(formatPlaybackTime(durationSec));
        if (m_timeTotalLbl->text() != totalText) {
            m_timeTotalLbl->setText(totalText);
        }
        if (!m_timeTotalLbl->isVisible()) m_timeTotalLbl->setVisible(true);
    }
}

void PlayerControlBar::updateHoverPill(bool visible, int sliderX, double seconds) {
    if (!m_hoverTimePill || !m_previewStrip || !m_seekSlider) return;
    if (!visible || m_duration <= 0.0 || !m_seekSlider->isVisible()) {
        if (m_hoverTimePill->isVisible()) m_hoverTimePill->setVisible(false);
        return;
    }
    const QString txt = formatPlaybackTime(seconds);
    if (txt != m_lastHoverText) {
        m_lastHoverText = txt;
        m_hoverTimePill->setText(txt);
        m_hoverTimePill->adjustSize();
        m_lastHoverPillW = std::max(48, m_hoverTimePill->sizeHint().width());
    }
    const int pillW = m_lastHoverPillW;
    const int pillH = 22;
    const int xInBar = m_seekSlider->x() + sliderX - (pillW / 2);
    const int maxX = std::max(14, m_previewStrip->width() - pillW - 14);
    const int clampedX = std::clamp(xInBar, 14, maxX);
    const QRect targetGeo(clampedX, std::max(0, m_previewStrip->height() - pillH - 2), pillW, pillH);
    if (m_hoverTimePill->geometry() != targetGeo) {
        m_hoverTimePill->setGeometry(targetGeo);
    }
    if (!m_hoverTimePill->isVisible()) m_hoverTimePill->setVisible(true);
}

bool PlayerControlBar::isInteracting() const {
    return m_isScrubbing
        || (m_volSlider && m_volSlider->isDragging())
        || underMouse()
        || (m_speedCombo && m_speedCombo->view() && m_speedCombo->view()->isVisible());
}

void PlayerControlBar::setFullscreenState(bool isFullscreen) {
    m_fsBtn->setIcon(makeVectorIcon(
        isFullscreen ? UiIcon::FullscreenExit : UiIcon::FullscreenEnter,
        QColor(0xFF, 0xFF, 0xFF), 16));
    m_fsBtn->setToolTip(isFullscreen
        ? QStringLiteral("Quitter le plein écran (F11)")
        : QStringLiteral("Plein écran (F11)"));
}

void PlayerControlBar::updateState(const PlayerState& st) {
    m_duration = st.duration;
    m_seekSlider->setDurationSeconds(st.duration);

    const bool hasErr = !st.errorMessage.isEmpty();
    if (m_errorRow->isVisible() != hasErr) m_errorRow->setVisible(hasErr);
    if (hasErr && m_errorLabel->text() != st.errorMessage) m_errorLabel->setText(st.errorMessage);

    if (st.paused != m_lastPaused) {
        m_lastPaused = st.paused;
        m_playPauseBtn->setIcon(makeVectorIcon(
            st.paused ? UiIcon::Play : UiIcon::Pause,
            QColor(0xFF, 0xFF, 0xFF), 19));
    }

    if (m_livePulse && m_livePulse->isVisible() != st.isLive) m_livePulse->setVisible(st.isLive);
    if (m_jumpLiveBtn->isVisible() != st.isLive) m_jumpLiveBtn->setVisible(st.isLive);
    const bool showSeek = !st.isLive && st.duration > 0.0;
    if (m_seekSlider->isVisible() != showSeek) m_seekSlider->setVisible(showSeek);
    if (!showSeek && m_hoverTimePill && m_hoverTimePill->isVisible()) {
        m_hoverTimePill->setVisible(false);
    }

    if (st.muted != m_lastMuted) {
        m_lastMuted = st.muted;
        m_muteBtn->setIcon(makeVectorIcon(
            st.muted ? UiIcon::VolumeOff : UiIcon::VolumeOn,
            st.muted ? QColor(0xFF, 0x3B, 0x4E) : QColor(0xFF, 0xFF, 0xFF), 16));
        m_muteBtn->setToolTip(st.muted ? QStringLiteral("Activer le son (M)") : QStringLiteral("Muet (M)"));
    }

    if (m_bufferingBadge->isVisible() != st.buffering) m_bufferingBadge->setVisible(st.buffering);

    if (m_volSlider && !m_volSlider->isDragging()) {
        const int volPct = st.muted ? 0 : std::clamp(static_cast<int>(std::lround(st.volume * 100.0)), 0, 100);
        if (volPct != m_lastVolPct) {
            m_lastVolPct = volPct;
            const QSignalBlocker blocker(m_volSlider);
            m_volSlider->setValue(volPct);
            m_volSlider->setToolTip(QStringLiteral("Volume : %1 % (molette supportée)").arg(volPct));
        }
    }

    {
        static constexpr double kRates[] = {0.5, 0.75, 1.0, 1.25, 1.5, 2.0};
        const int count = std::min(m_speedCombo->count(), static_cast<int>(std::size(kRates)));
        int bestIdx = 2;
        double bestDiff = 99.0;
        for (int i = 0; i < count; ++i) {
            const double diff = std::abs(kRates[i] - st.playbackRate);
            if (diff < bestDiff) {
                bestDiff = diff;
                bestIdx = i;
            }
        }
        if (m_speedCombo->currentIndex() != bestIdx) {
            const QSignalBlocker blocker(m_speedCombo);
            m_speedCombo->setCurrentIndex(bestIdx);
        }
    }

    if (st.videoHeight != m_lastVideoHeight) {
        m_lastVideoHeight = st.videoHeight;
        if (st.videoHeight > 0) {
            m_resBadge->setText(QStringLiteral("%1p").arg(st.videoHeight));
            m_resBadge->setVisible(true);
        } else {
            m_resBadge->setVisible(false);
        }
    }

    if (st.isLive) {
        updateTimeLabels(0.0, 0.0, true);
    } else if (!m_isScrubbing) {
        updateTimeLabels(st.currentTime, st.duration, false);
        if (st.duration > 0.0) {
            const int sliderVal = std::clamp(static_cast<int>(std::lround((st.currentTime / st.duration) * 1000.0)), 0, 1000);
            if (m_seekSlider->value() != sliderVal) {
                m_seekSlider->setValue(sliderVal);
            }
        }
    }
}

} // namespace evw
