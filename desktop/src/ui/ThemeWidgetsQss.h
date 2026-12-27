#pragma once

#include <QString>

namespace evw {

// Player controls, cards, inputs, progress bars, scrollbars, menus, and settings rows.
inline QString themeWidgetsQss() {
    return QStringLiteral(R"QSS(
/* Player buttons */
QPushButton#PlayCircleBtn {
    background-color: #E8112D;
    border: none;
    border-radius: 22px;
    min-width: 44px;
    max-width: 44px;
    min-height: 44px;
    max-height: 44px;
    padding: 0px;
}
QPushButton#PlayCircleBtn:hover {
    background-color: #FF3B4E;
}
QPushButton#PlayCircleBtn:pressed {
    background-color: #B00D22;
}
QPushButton#PlayerGlassBtn {
    background-color: rgba(0, 0, 0, 120);
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.18);
    border-radius: 17px;
    padding: 0px 14px;
    font-weight: 800;
    font-size: 12px;
}
QPushButton#PlayerGlassBtn:hover {
    background-color: rgba(255, 255, 255, 0.16);
    border-color: rgba(255, 255, 255, 0.34);
}
QPushButton#PlayerGlassBtn:pressed {
    background-color: rgba(0, 0, 0, 170);
}
QPushButton#PlayerCircleIconBtn {
    background-color: rgba(0, 0, 0, 128);
    border: 1px solid rgba(255, 255, 255, 0.18);
    border-radius: 17px;
    padding: 0px;
}
QPushButton#PlayerCircleIconBtn:hover {
    background-color: rgba(255, 255, 255, 0.18);
    border-color: rgba(255, 255, 255, 0.36);
}
QPushButton#PlayerCircleIconBtn:pressed {
    background-color: rgba(0, 0, 0, 180);
}
QPushButton#PlayerIconBtn {
    background-color: transparent;
    border: none;
    border-radius: 16px;
    padding: 0px;
}
QPushButton#PlayerIconBtn:hover {
    background-color: rgba(255, 255, 255, 0.14);
}
QPushButton#PlayerIconBtn:pressed {
    background-color: rgba(255, 255, 255, 0.08);
}
QPushButton#PlayerSkipBtn {
    background-color: transparent;
    color: #E6EAF0;
    border: none;
    border-radius: 16px;
    padding: 0px 10px;
    font-weight: 900;
    font-style: italic;
    font-size: 12px;
}
QPushButton#PlayerSkipBtn:hover {
    background-color: rgba(255, 255, 255, 0.14);
    color: #FFFFFF;
}
QPushButton#PlayerSkipBtn:pressed {
    background-color: rgba(255, 255, 255, 0.08);
}
QFrame#VolumeCluster {
    background-color: rgba(255, 255, 255, 0.07);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 17px;
}
QFrame#VolumeCluster:hover {
    background-color: rgba(255, 255, 255, 0.11);
    border-color: rgba(255, 255, 255, 0.18);
}
QFrame#PlayerDivider {
    background-color: rgba(255, 255, 255, 0.16);
    border: none;
}
QPushButton#LivePillBtn {
    background-color: #E8112D;
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.20);
    border-top: 1px solid rgba(255, 255, 255, 0.32);
    border-radius: 4px;
    padding: 3px 10px;
    font-weight: 900;
    font-style: italic;
    font-size: 11px;
    letter-spacing: 0.6px;
}
QPushButton#LivePillBtn:hover {
    background-color: #FF3B4E;
    border-top-color: rgba(255, 255, 255, 0.44);
}
QPushButton#LivePillBtn:pressed {
    background-color: #B80D24;
    border-top-color: rgba(255, 255, 255, 0.14);
}

/* ── Cards & Containers (layered surfaces + hairline specular top borders) ── */
QAbstractButton#ClickableCard {
    background-color: #10151F;
    border: 1px solid #1E2636;
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 12px;
}
QAbstractButton#ClickableCard:hover {
    background-color: #161D2B;
    border-color: #E8112D;
    border-top-color: rgba(255, 255, 255, 0.20);
}
QAbstractButton#ClickableCard:pressed {
    background-color: #111620;
    border-color: #B80D24;
    border-top-color: rgba(255, 255, 255, 0.06);
}
QAbstractButton#ClickableCard:focus {
    border: 2px solid #1E6BFF;
}
QAbstractButton#TileCard {
    background-color: transparent;
    border: 1px solid transparent;
    border-top: 1px solid rgba(255, 255, 255, 0.06);
    border-radius: 12px;
}
QAbstractButton#TileCard:hover {
    background-color: #141923;
    border-color: #2E384B;
    border-top-color: rgba(255, 255, 255, 0.16);
}
QAbstractButton#TileCard:pressed {
    background-color: #0C1018;
    border-color: #1E6BFF;
    border-top-color: rgba(255, 255, 255, 0.06);
}
QAbstractButton#TileCard:focus {
    border: 2px solid #1E6BFF;
}
QFrame#StaticCard, QFrame#SettingsCard {
    background-color: #0D111A;
    border: 1px solid #1E2636;
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 14px;
}
QPushButton#PrimaryBtn:focus, QPushButton#SecondaryBtn:focus,
QPushButton#DangerBtn:focus, QPushButton#ArrowBtn:focus {
    border: 2px solid #5B96FF;
}
QFrame#ProfileCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #0F2040, stop:0.52 #0D111A, stop:1 #2E0B14);
    border: 1px solid #2A3548;
    border-top: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 16px;
}
QFrame#StateCard {
    background-color: #0D111A;
    border: 1px dashed #2A3446;
    border-top: 1px solid rgba(255, 255, 255, 0.06);
    border-radius: 14px;
}
QFrame#SkeletonCard {
    background-color: #0D111A;
    border: 1px solid #182030;
    border-top: 1px solid rgba(255, 255, 255, 0.05);
    border-radius: 14px;
}
QFrame#SkeletonBlock {
    background-color: #171E2B;
    border: none;
    border-radius: 8px;
}
QFrame#SkeletonHero {
    background-color: #171E2B;
    border: none;
    border-radius: 16px;
}
QLabel#StateCardIcon {
    background-color: #141923;
    border: 1px solid #333D4F;
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 28px;
}
QLabel#StateCardTitle {
    font-size: 17px;
    font-weight: 800;
    color: #F5F7FA;
    background: transparent;
    border: none;
}
QLabel#StateCardSub {
    font-size: 13px;
    color: #8A94A6;
    background: transparent;
    border: none;
}
QScrollArea#CarouselScroll {
    background: transparent;
    border: none;
}
QWidget#CarouselContent {
    background: transparent;
}
QDialog#PosterZoomDialog {
    background-color: #06080C;
    border: 1px solid #232A37;
}
QLabel#PosterZoomTitle {
    font-size: 16px;
    font-weight: 900;
    font-style: italic;
    color: #FFFFFF;
    background: transparent;
    border: none;
}
QLabel#CacheFeedback {
    color: #4ADE80;
    font-size: 12px;
    font-weight: 800;
}
QLabel#AccountStatusBadge {
    color: #FF7A88;
    background-color: rgba(232, 17, 45, 0.14);
    border: 1px solid rgba(232, 17, 45, 0.42);
    border-radius: 4px;
    padding: 1px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
}
QLabel#AccountStatusBadge[connected="true"] {
    color: #4ADE80;
    background-color: rgba(34, 197, 94, 0.14);
    border: 1px solid rgba(34, 197, 94, 0.42);
}
QFrame#ChampCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2D2106, stop:0.58 #16140D, stop:1 #0D111A);
    border: 1px solid rgba(255, 184, 28, 0.58);
    border-top: 1px solid rgba(255, 255, 255, 0.16);
    border-radius: 12px;
}
QFrame#HeroCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0F2040, stop:0.56 #0D111A, stop:1 #240A12);
    border: 1px solid #263042;
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 14px;
}
QFrame#LaunchPanel {
    background-color: #10151F;
    border: 1px solid rgba(30, 107, 255, 0.45);
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 12px;
}
QFrame#RankRow {
    background-color: transparent;
    border: 1px solid transparent;
    border-top: 1px solid transparent;
    border-radius: 9px;
}
QFrame#RankRow:hover {
    background-color: #141B28;
    border-color: #263042;
    border-top-color: rgba(255, 255, 255, 0.10);
}
QFrame#MatchRow {
    background-color: #0A0E16;
    border: 1px solid #1B2230;
    border-top: 1px solid rgba(255, 255, 255, 0.06);
    border-radius: 11px;
}
QFrame#MatchRow:hover {
    background-color: #0F141F;
    border-color: #2E384B;
    border-top-color: rgba(255, 255, 255, 0.12);
}
QFrame#WinnerBox {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 rgba(255, 184, 28, 0.16),
        stop:1 rgba(255, 184, 28, 0.02));
    border: 1px solid rgba(255, 184, 28, 0.42);
    border-top: 1px solid rgba(255, 255, 255, 0.14);
    border-radius: 10px;
}
QFrame#Divider {
    background-color: #1A202B;
    border: none;
    max-height: 1px;
    min-height: 1px;
}

/* ── Inputs ── */
QLineEdit, QComboBox {
    background-color: #10141C;
    border: 1px solid #232A37;
    border-top: 1px solid rgba(255, 255, 255, 0.06);
    border-radius: 10px;
    padding: 7px 12px;
    color: #F5F7FA;
    font-size: 13px;
    min-height: 20px;
    selection-background-color: #1E6BFF;
}
QLineEdit:hover, QComboBox:hover {
    border-color: #333D4F;
    border-top-color: rgba(255, 255, 255, 0.12);
    background-color: #131820;
}
QLineEdit:focus, QComboBox:focus {
    border: 1px solid #1E6BFF;
    background-color: #131925;
}
QComboBox {
    padding: 7px 6px 7px 12px;
    font-weight: 700;
}
QComboBox::drop-down {
    border: none;
    width: 24px;
}
QComboBox::down-arrow {
    image: none;
    width: 0px;
    height: 0px;
}
QComboBox#SpeedCombo {
    background-color: rgba(255, 255, 255, 0.08);
    border: 1px solid rgba(255, 255, 255, 0.14);
    border-radius: 12px;
    padding: 2px 4px 2px 11px;
    font-size: 12px;
    font-weight: 800;
    color: #FFFFFF;
    min-height: 0px;
}
QComboBox#SpeedCombo:hover {
    background-color: rgba(255, 255, 255, 0.15);
    border-color: rgba(255, 255, 255, 0.28);
}
QComboBox#SpeedCombo::drop-down {
    border: none;
    border-top-right-radius: 12px;
    border-bottom-right-radius: 12px;
    width: 18px;
}
QComboBox QAbstractItemView {
    background-color: #10141C;
    border: 1px solid #333D4F;
    border-radius: 10px;
    padding: 4px;
    outline: 0;
    selection-background-color: #1E6BFF;
    selection-color: #FFFFFF;
}
QComboBox QAbstractItemView::item {
    padding: 8px 12px;
    border-radius: 7px;
    color: #F5F7FA;
    min-height: 24px;
}
QComboBox QAbstractItemView::item:selected,
QComboBox QAbstractItemView::item:hover {
    background-color: #1E6BFF;
    color: #FFFFFF;
}

/* ── Progress Bars ── */
QProgressBar#ThumbProgress {
    background-color: rgba(0, 0, 0, 0.65);
    border: none;
    border-radius: 2px;
}
QProgressBar#ThumbProgress::chunk {
    background-color: #E8112D;
    border-radius: 2px;
}
QProgressBar#LaunchProgress {
    background-color: #1E2532;
    border: none;
    border-radius: 3px;
}
QProgressBar#LaunchProgress::chunk {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #1E6BFF, stop:1 #E8112D);
    border-radius: 3px;
}

/* ── Scrollbars ── */
QScrollArea {
    border: none;
    background-color: transparent;
}
QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px 0 2px 0;
}
QScrollBar::handle:vertical {
    background: #283142;
    border-radius: 4px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background: #46536B;
}
QScrollBar::handle:vertical:pressed {
    background: #1E6BFF;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    height: 0;
    background: none;
}
QScrollBar:horizontal {
    background: transparent;
    height: 8px;
    margin: 0 2px 0 2px;
}
QScrollBar::handle:horizontal {
    background: #283142;
    border-radius: 4px;
    min-width: 28px;
}
QScrollBar::handle:horizontal:hover {
    background: #46536B;
}
QScrollBar::handle:horizontal:pressed {
    background: #1E6BFF;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    width: 0;
    background: none;
}

/* ── Menus & Tooltips ── */
QMenu {
    background-color: #10141C;
    border: 1px solid #333D4F;
    border-radius: 10px;
    padding: 5px;
}
QMenu::item {
    padding: 8px 16px;
    border-radius: 7px;
    color: #F5F7FA;
    font-size: 12px;
    font-weight: 600;
}
QMenu::item:selected {
    background-color: #1E6BFF;
    color: #FFFFFF;
}
QToolTip {
    background-color: #161B25;
    color: #F5F7FA;
    border: 1px solid #333D4F;
    border-radius: 7px;
    padding: 5px 9px;
    font-size: 11px;
    font-weight: 700;
}

/* ── Player Badges & Time ── */
QLabel#TimeLabel {
    color: #FFFFFF;
    font-size: 13px;
    font-weight: 800;
}
QLabel#TimeTotalLabel {
    color: #A3ACBB;
    font-size: 13px;
    font-weight: 600;
}
QLabel#SeekPreviewPill {
    background-color: #F5F7FA;
    color: #06080C;
    border: 1px solid rgba(255, 255, 255, 0.24);
    border-top: 1px solid #FFFFFF;
    border-radius: 5px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 900;
}
QLabel#PlayerMetaPill {
    background-color: rgba(255, 255, 255, 0.10);
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.16);
    border-top: 1px solid rgba(255, 255, 255, 0.28);
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 900;
    font-style: italic;
}
QLabel#BufferingBadge {
    background-color: rgba(255, 184, 28, 0.16);
    color: #FFD15C;
    border: 1px solid rgba(255, 184, 28, 0.45);
    border-top: 1px solid rgba(255, 255, 255, 0.14);
    border-radius: 4px;
    padding: 2px 9px;
    font-size: 11px;
    font-weight: 800;
}

/* ── Settings rows ── */
QLabel#SettingTitle {
    color: #F5F7FA;
    font-size: 14px;
    font-weight: 800;
}
QLabel#SettingDesc {
    color: #8A94A6;
    font-size: 12px;
}
QLabel#KeyCap {
    background-color: #161B25;
    color: #F5F7FA;
    border: 1px solid #333D4F;
    border-bottom: 2px solid #333D4F;
    border-radius: 6px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 800;
}

/* ── Results & Rankings rows (centralized QSS to avoid per-row style reparsing) ── */
QLabel#AvatarLabel {
    background: transparent;
    border: none;
}
QLabel#MatchAthleteName {
    font-weight: 800;
    font-size: 14px;
    color: #F5F7FA;
    background: transparent;
    border: none;
}
QLabel#WinnerName {
    font-weight: 900;
    font-size: 15px;
    color: #FFFFFF;
    background: transparent;
    border: none;
}
QFrame#WinnerBadgeWrap {
    background-color: #FFB81C;
    border: none;
    border-top: 1px solid rgba(255, 255, 255, 0.40);
    border-radius: 4px;
}
QLabel#WinnerPillText {
    color: #06080C;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.7px;
    background: transparent;
    border: none;
}
QLabel#ScorePill {
    background-color: #F5F7FA;
    color: #06080C;
    border: 1px solid rgba(255, 255, 255, 0.34);
    border-top: 1px solid #FFFFFF;
    border-radius: 6px;
    padding: 0px 12px;
    font-size: 15px;
    font-weight: 900;
    font-style: italic;
}
QLabel#LoserName {
    font-weight: 600;
    font-size: 13px;
    color: #5C6678;
    background: transparent;
    border: none;
}
QLabel#DivisionChip {
    font-size: 11px;
    font-weight: 800;
    color: #C3CAD6;
    background-color: #141923;
    border: 1px solid #232A37;
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 4px;
    padding: 2px 8px;
}
QPushButton#MatchHideBtn {
    background: transparent;
    border: none;
    color: #5C6678;
    font-size: 11px;
    font-weight: 700;
    padding: 1px 4px;
}
QPushButton#MatchHideBtn:hover {
    color: #C3CAD6;
}
QLabel#RankBadgeGold {
    background-color: #FFB81C;
    color: #06080C;
    border: none;
    border-top: 1px solid rgba(255, 255, 255, 0.44);
    border-radius: 5px;
    font-size: 13px;
    font-weight: 900;
    font-style: italic;
}
QLabel#RankBadgeSilver {
    background-color: #D5DBE5;
    color: #06080C;
    border: none;
    border-top: 1px solid rgba(255, 255, 255, 0.52);
    border-radius: 5px;
    font-size: 13px;
    font-weight: 900;
    font-style: italic;
}
QLabel#RankBadgeBronze {
    background-color: #E08A3C;
    color: #06080C;
    border: none;
    border-top: 1px solid rgba(255, 255, 255, 0.34);
    border-radius: 5px;
    font-size: 13px;
    font-weight: 900;
    font-style: italic;
}
QLabel#RankBadgeDefault {
    background-color: #141923;
    color: #C3CAD6;
    border: 1px solid #232A37;
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 5px;
    font-size: 12px;
    font-weight: 900;
    font-style: italic;
}
QLabel#MoveBadgeNew {
    color: #FFD15C;
    background-color: rgba(255, 184, 28, 0.15);
    border: 1px solid rgba(255, 184, 28, 0.45);
    border-top: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 4px;
    padding: 0px 7px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
}
QLabel#MoveBadgeDown {
    color: #FF6B7A;
    background-color: rgba(232, 17, 45, 0.14);
    border: 1px solid rgba(232, 17, 45, 0.40);
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 4px;
    padding: 0px 7px;
    font-size: 10px;
    font-weight: 900;
}
QLabel#MoveBadgeUp {
    color: #4ADE80;
    background-color: rgba(34, 197, 94, 0.14);
    border: 1px solid rgba(34, 197, 94, 0.40);
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 4px;
    padding: 0px 7px;
    font-size: 10px;
    font-weight: 900;
}
QLabel#ChampBadgeText {
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 1.2px;
    color: #FFD15C;
    background: transparent;
}
QLabel#ChampName {
    font-size: 18px;
    font-weight: 900;
    color: #FFFFFF;
    background: transparent;
}
QLabel#ChampCountry {
    font-size: 12px;
    font-weight: 700;
    color: #C3CAD6;
    background: transparent;
}
QLabel#RankNameTop {
    font-size: 14px;
    font-weight: 800;
    color: #FFFFFF;
    background: transparent;
    border: none;
}
QLabel#RankName {
    font-size: 13px;
    font-weight: 700;
    color: #E6EAF0;
    background: transparent;
    border: none;
}
QLabel#RankCountry {
    font-size: 12px;
    font-weight: 600;
    color: #8A94A6;
    background: transparent;
    border: none;
}
/* ── In-App Update Banner ── */
QFrame#UpdateBanner {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 #101A32, stop:0.5 #121722, stop:1 #2A1019);
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-bottom: 1px solid #263147;
}
QLabel#UpdateBannerBadge {
    color: #FFFFFF;
    background-color: #0B5FFF;
    border: 1px solid rgba(255, 255, 255, 0.24);
    border-top: 1px solid rgba(255, 255, 255, 0.42);
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#UpdateBannerText {
    color: #F0F4FA;
    font-size: 12px;
    font-weight: 700;
    background: transparent;
}
QProgressBar#UpdateProgress {
    background-color: rgba(255, 255, 255, 0.10);
    border: none;
    border-radius: 3px;
    min-height: 6px;
    max-height: 6px;
}
QProgressBar#UpdateProgress::chunk {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0B5FFF, stop:1 #E8112D);
    border-radius: 3px;
}
)QSS");
}

} // namespace evw
