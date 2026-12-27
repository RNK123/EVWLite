#pragma once

#include "model/EvwModels.h"
#include <QSlider>

class QComboBox;
class QLabel;
class QPushButton;
class QShowEvent;

namespace evw {
namespace motion { class LivePulseBadge; }

class SeekSlider : public QSlider {
    Q_OBJECT
public:
    explicit SeekSlider(QWidget* parent = nullptr);
    void setDurationSeconds(double duration) { m_duration = duration; }

signals:
    void seekCommitted(int value);
    void draggingChanged(bool dragging);
    void previewValueChanged(int value);
    void hoverPreviewChanged(bool visible, int xPos, double seconds);

protected:
    void paintEvent(QPaintEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    int valueForX(double x) const;
    double m_duration = 0.0;
    double m_hoverRatio = -1.0;
    int m_lastHoverX = -1;
    qint64 m_lastHoverSec = -1;
    bool m_hovered = false;
    bool m_dragging = false;
};

class VolumeSlider : public QSlider {
    Q_OBJECT
public:
    explicit VolumeSlider(QWidget* parent = nullptr);
    bool isDragging() const { return m_dragging; }

signals:
    void draggingChanged(bool dragging);

protected:
    void paintEvent(QPaintEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    int valueForX(double x) const;
    bool m_hovered = false;
    bool m_dragging = false;
};

class PlayerControlBar : public QWidget {
    Q_OBJECT
public:
    explicit PlayerControlBar(QWidget* parent = nullptr);
    void updateState(const PlayerState& st);
    void setFullscreenState(bool isFullscreen);
    bool isInteracting() const;
    QSize minimumSizeHint() const override;

signals:
    void playPauseClicked();
    void seekToRequested(double seconds);
    void seekByRequested(double deltaSeconds);
    void jumpLiveClicked();
    void toggleMuteClicked();
    void volumeChanged(double volume);
    void rateChanged(double rate);
    void fullscreenClicked();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void updateSkipButtonVisibility(int width);
    void updateTimeLabels(double currentSec, double durationSec, bool isLive);
    void updateHoverPill(bool visible, int sliderX, double seconds);

    QWidget* m_errorRow = nullptr;
    QLabel* m_errorLabel = nullptr;
    QWidget* m_previewStrip = nullptr;
    QLabel* m_hoverTimePill = nullptr;
    QPushButton* m_rew30Btn = nullptr;
    QPushButton* m_rew10Btn = nullptr;
    QPushButton* m_rew5Btn = nullptr;
    QPushButton* m_fwd5Btn = nullptr;
    QPushButton* m_fwd10Btn = nullptr;
    QPushButton* m_fwd30Btn = nullptr;
    QPushButton* m_playPauseBtn = nullptr;
    SeekSlider* m_seekSlider = nullptr;
    QLabel* m_timeCurrentLbl = nullptr;
    QLabel* m_timeTotalLbl = nullptr;
    QLabel* m_bufferingBadge = nullptr;
    motion::LivePulseBadge* m_livePulse = nullptr;
    QPushButton* m_jumpLiveBtn = nullptr;
    QLabel* m_resBadge = nullptr;
    QPushButton* m_muteBtn = nullptr;
    VolumeSlider* m_volSlider = nullptr;
    QComboBox* m_speedCombo = nullptr;
    QPushButton* m_fsBtn = nullptr;

    double m_duration = 0.0;
    bool m_isScrubbing = false;
    bool m_lastPaused = true;
    bool m_lastMuted = false;
    int m_lastVolPct = -1;
    int m_lastVideoHeight = -1;
    QString m_lastHoverText;
    int m_lastHoverPillW = 48;
};

} // namespace evw
