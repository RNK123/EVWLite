#pragma once

#include <QString>

namespace evw {

// "Sport dynamique" theme — East (#1E6BFF) vs West (#E8112D), gold for champions/winners.
inline QString darkThemeQss() {
    return QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Noto Sans", "Segoe UI", sans-serif;
    color: #F5F7FA;
    outline: none;
}
QLabel {
    background-color: transparent;
}

/* ── Root surfaces ── */
QMainWindow, QDialog,
QWidget#CentralRoot, QWidget#CatalogRoot, QWidget#EventRoot, QWidget#StageRoot,
QWidget#EventsRoot, QWidget#RankingsRoot, QWidget#ResultsRoot, QWidget#AccountRoot,
QWidget#ScrollContent {
    background-color: #06080C;
}

/* ── Top navigation bar ── */
QWidget#TopBar {
    background-color: #090C12;
    border-bottom: 1px solid #1C2331;
}
QPushButton#TabBtn {
    background-color: transparent;
    color: #8A94A6;
    border: 1px solid transparent;
    border-radius: 8px;
    padding: 0px 14px;
    font-size: 13px;
    font-weight: 800;
    letter-spacing: 0.6px;
}
QPushButton#TabBtn:hover {
    color: #F5F7FA;
    background-color: rgba(255, 255, 255, 0.06);
}
QPushButton#TabBtn:pressed {
    background-color: rgba(255, 255, 255, 0.03);
}
QPushButton#TabBtn:focus {
    border-color: rgba(30, 107, 255, 0.65);
}
QPushButton#TabBtn[active="true"] {
    color: #FFFFFF;
}
QFrame#TabIndicator {
    border: none;
    border-radius: 1px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #1E6BFF, stop:1 #E8112D);
}
QPushButton#AccountChip {
    background-color: rgba(232, 17, 45, 0.14);
    color: #FF6B7A;
    border: 1px solid rgba(232, 17, 45, 0.48);
    border-radius: 17px;
    padding: 0px 14px 0px 10px;
    font-size: 12px;
    font-weight: 800;
}
QPushButton#AccountChip:hover {
    background-color: #E8112D;
    color: #FFFFFF;
    border-color: #FF3B4E;
}
QPushButton#AccountChip:pressed {
    background-color: #B80D24;
    border-color: #B80D24;
}
QPushButton#AccountChip:focus {
    border: 1px solid #FFB3BC;
}
QPushButton#AccountChip[connected="true"] {
    background-color: #151B26;
    color: #F5F7FA;
    border: 1px solid #2E384B;
}
QPushButton#AccountChip[connected="true"]:hover {
    background-color: #1E2636;
    border-color: #4C8DFF;
}
QPushButton#AccountChip[connected="true"]:pressed {
    background-color: #121721;
}
QLineEdit#TopSearch {
    background-color: #10141C;
    border: 1px solid #232A37;
    border-radius: 17px;
    padding: 6px 14px;
    font-size: 13px;
}
QLineEdit#TopSearch:focus {
    border: 1px solid #1E6BFF;
    background-color: #131925;
}

/* ── Page Typography ── */
QLabel#PageTitle {
    color: #FFFFFF;
    font-size: 28px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: -0.2px;
}
QLabel#PageSubtitle {
    color: #8A94A6;
    font-size: 13px;
    font-weight: 500;
}
QLabel#SectionTitle {
    color: #FFFFFF;
    font-size: 15px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.9px;
}
QLabel#CardTitle {
    color: #F5F7FA;
    font-size: 14px;
    font-weight: 800;
}
QLabel#HeroTitle {
    color: #FFFFFF;
    font-size: 24px;
    font-weight: 900;
    letter-spacing: -0.3px;
}
QLabel#HeroTitleXL {
    color: #FFFFFF;
    font-size: 34px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: -0.4px;
}
QLabel#MutedLabel {
    color: #8A94A6;
}
QLabel#DimLabel {
    color: #5C6678;
}
QLabel#GoldLabel {
    color: #FFB81C;
    font-weight: 800;
}
QLabel#Kicker {
    color: #4C8DFF;
    font-size: 11px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 1.4px;
}

/* ── Badges (sport: italic caps, 4px corners) ── */
QLabel#CountPill {
    background-color: #161B25;
    color: #C3CAD6;
    border: 1px solid #232A37;
    border-radius: 11px;
    padding: 1px 9px;
    font-size: 11px;
    font-weight: 800;
}
QLabel#AccentBadge {
    background-color: #E8112D;
    color: #FFFFFF;
    border: none;
    border-radius: 4px;
    padding: 3px 9px;
    font-size: 11px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.7px;
}
QLabel#EastBadge {
    background-color: rgba(30, 107, 255, 0.16);
    color: #7FB0FF;
    border: 1px solid rgba(30, 107, 255, 0.45);
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#EastSolidBadge {
    background-color: #1E6BFF;
    color: #FFFFFF;
    border: none;
    border-radius: 4px;
    padding: 3px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#WestBadge {
    background-color: rgba(232, 17, 45, 0.16);
    color: #FF7A88;
    border: 1px solid rgba(232, 17, 45, 0.45);
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#LiveOverlayBadge {
    background-color: #E8112D;
    color: #FFFFFF;
    border: none;
    border-radius: 4px;
    padding: 3px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.7px;
}
QLabel#DurationOverlayBadge {
    background-color: rgba(6, 8, 12, 0.86);
    color: #F5F7FA;
    border: none;
    border-radius: 4px;
    padding: 2px 7px;
    font-size: 10px;
    font-weight: 800;
}
QLabel#UpcomingOverlayBadge {
    background-color: #FFB81C;
    color: #06080C;
    border: none;
    border-radius: 4px;
    padding: 3px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#GoldBadge {
    background-color: rgba(255, 184, 28, 0.15);
    color: #FFD15C;
    border: 1px solid rgba(255, 184, 28, 0.45);
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 10px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.7px;
}

/* ── Player & Stage Overlays ── */
QWidget#PlayerBar {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
        stop:0 rgba(0, 0, 0, 0),
        stop:0.24 rgba(4, 6, 10, 128),
        stop:0.58 rgba(4, 6, 10, 212),
        stop:1 rgba(4, 6, 10, 244));
    border: none;
}
QWidget#StageTopBar {
    background-color: #090C12;
    border-bottom: 1px solid #1C2331;
}
QWidget#StageTopBar[playerMode="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
        stop:0 rgba(4, 6, 10, 232),
        stop:0.58 rgba(4, 6, 10, 118),
        stop:1 rgba(0, 0, 0, 0));
    border-bottom: none;
}
QWidget#ErrorBanner {
    background-color: rgba(60, 8, 16, 236);
    border-bottom: 1px solid rgba(232, 17, 45, 0.6);
}
QFrame#LoginBanner {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0D1A33, stop:0.5 #10141C, stop:1 #2A0A12);
    border: 1px solid #333D4F;
    border-radius: 14px;
}

/* ── Buttons ── */
QPushButton#PrimaryBtn {
    background-color: #E8112D;
    color: #FFFFFF;
    border: none;
    border-radius: 10px;
    padding: 10px 20px;
    font-weight: 900;
    font-size: 13px;
    letter-spacing: 0.3px;
}
QPushButton#PrimaryBtn:hover {
    background-color: #FF3B4E;
}
QPushButton#PrimaryBtn:pressed {
    background-color: #B00D22;
}
QPushButton#PrimaryBtn:focus {
    border: 2px solid #FFB3BC;
}
QPushButton#PrimaryBtn:disabled {
    background-color: #3A0F18;
    color: #8A94A6;
}
QPushButton#GlassBtn {
    background-color: rgba(255, 255, 255, 0.11);
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.24);
    border-radius: 10px;
    padding: 10px 18px;
    font-weight: 800;
    font-size: 13px;
}
QPushButton#GlassBtn:hover {
    background-color: rgba(255, 255, 255, 0.20);
    border-color: rgba(255, 255, 255, 0.44);
}
QPushButton#GlassBtn:pressed {
    background-color: rgba(255, 255, 255, 0.08);
}
QPushButton#GlassBtn:focus {
    border: 2px solid #4C8DFF;
}
QPushButton#GoldBtn {
    background-color: #FFB81C;
    color: #06080C;
    border: none;
    border-radius: 10px;
    padding: 10px 20px;
    font-weight: 900;
    font-size: 13px;
}
QPushButton#GoldBtn:hover {
    background-color: #FFD15C;
}
QPushButton#GoldBtn:pressed {
    background-color: #D99A0E;
}
QPushButton#GoldBtn:focus {
    border: 2px solid #FFE7A3;
}
QPushButton#SecondaryBtn {
    background-color: #161B25;
    color: #E6EAF0;
    border: 1px solid #2A3240;
    border-radius: 10px;
    padding: 8px 15px;
    font-weight: 700;
    font-size: 12px;
}
QPushButton#SecondaryBtn:hover {
    background-color: #1E2532;
    border-color: #3D485C;
    color: #FFFFFF;
}
QPushButton#SecondaryBtn:pressed {
    background-color: #12161E;
}
QPushButton#SecondaryBtn:focus {
    border: 1px solid #1E6BFF;
}
QPushButton#DangerBtn {
    background-color: transparent;
    color: #FF6B7A;
    border: 1px solid rgba(232, 17, 45, 0.45);
    border-radius: 10px;
    padding: 8px 15px;
    font-weight: 800;
    font-size: 12px;
}
QPushButton#DangerBtn:hover {
    background-color: rgba(232, 17, 45, 0.16);
    border-color: #FF3B4E;
    color: #FFFFFF;
}
QPushButton#DangerBtn:pressed {
    background-color: rgba(232, 17, 45, 0.28);
}
QPushButton#DangerBtn:focus {
    border: 2px solid #FF6B7A;
}

/* Segmented pills (filters) */
QPushButton#PillBtn {
    background-color: #10141C;
    color: #C3CAD6;
    border: 1px solid #232A37;
    border-radius: 17px;
    padding: 7px 16px;
    font-weight: 800;
    font-size: 12px;
    min-height: 20px;
}
QPushButton#PillBtn:hover {
    background-color: #161B25;
    border-color: #333D4F;
    color: #FFFFFF;
}
QPushButton#PillBtn:focus {
    border: 1px solid #1E6BFF;
}
QPushButton#PillBtn[active="true"] {
    background-color: #F5F7FA;
    border-color: #F5F7FA;
    color: #06080C;
    font-weight: 900;
}
QPushButton#SpoilerPill {
    background-color: #10141C;
    color: #8A94A6;
    border: 1px solid #232A37;
    border-radius: 17px;
    padding: 7px 15px;
    font-weight: 800;
    font-size: 12px;
    min-height: 20px;
}
QPushButton#SpoilerPill:hover {
    background-color: #161B25;
    border-color: #333D4F;
    color: #FFFFFF;
}
QPushButton#SpoilerPill[active="true"] {
    background-color: rgba(30, 107, 255, 0.16);
    border-color: rgba(30, 107, 255, 0.55);
    color: #7FB0FF;
}
QPushButton#GhostLinkBtn, QPushButton#SeeAllBtn {
    background-color: transparent;
    color: #4C8DFF;
    border: none;
    padding: 3px 2px;
    font-size: 12px;
    font-weight: 800;
    text-align: left;
}
QPushButton#GhostLinkBtn:hover, QPushButton#SeeAllBtn:hover {
    color: #9DC1FF;
}
QPushButton#IconBtn {
    background-color: #10141C;
    color: #E6EAF0;
    border: 1px solid #232A37;
    border-radius: 18px;
    padding: 0px;
}
QPushButton#IconBtn:hover {
    background-color: #1E2532;
    border-color: #3D485C;
}
QPushButton#IconBtn:focus {
    border: 1px solid #1E6BFF;
}
QPushButton#ArrowBtn {
    background-color: #151B26;
    border: 1px solid #2A3446;
    border-radius: 16px;
}
QPushButton#ArrowBtn:hover {
    background-color: #222B3C;
    border-color: #4C8DFF;
}
QPushButton#ArrowBtn:pressed {
    background-color: #10151F;
    border-color: #1E6BFF;
}
QPushButton#ArrowBtn:disabled {
    background-color: transparent;
    border-color: #181E29;
}
QPushButton#BackBtn {
    background-color: transparent;
    color: #C3CAD6;
    border: 1px solid #2A3446;
    border-radius: 17px;
    padding: 6px 14px 6px 10px;
    font-size: 12px;
    font-weight: 800;
}
QPushButton#BackBtn:hover {
    background-color: #161D2A;
    color: #FFFFFF;
    border-color: #4C8DFF;
}
QPushButton#BackBtn:pressed {
    background-color: #10151F;
}
QPushButton#BackBtn:focus {
    border: 1px solid #1E6BFF;
}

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
    border: none;
    border-radius: 4px;
    padding: 3px 10px;
    font-weight: 900;
    font-style: italic;
    font-size: 11px;
    letter-spacing: 0.6px;
}
QPushButton#LivePillBtn:hover {
    background-color: #FF3B4E;
}
QPushButton#LivePillBtn:pressed {
    background-color: #B80D24;
}

/* ── Cards & Containers ── */
QAbstractButton#ClickableCard {
    background-color: #10151F;
    border: 1px solid #1E2636;
    border-radius: 12px;
}
QAbstractButton#ClickableCard:hover {
    background-color: #161D2B;
    border-color: #E8112D;
}
QAbstractButton#ClickableCard:pressed {
    background-color: #111620;
    border-color: #B80D24;
}
QAbstractButton#ClickableCard:focus {
    border: 2px solid #1E6BFF;
}
QAbstractButton#TileCard {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 12px;
}
QAbstractButton#TileCard:hover {
    background-color: #111622;
    border-color: #2E384B;
}
QAbstractButton#TileCard:pressed {
    background-color: #0C1018;
    border-color: #1E6BFF;
}
QAbstractButton#TileCard:focus {
    border: 2px solid #1E6BFF;
}
QFrame#StaticCard {
    background-color: #0D111A;
    border: 1px solid #1E2636;
    border-radius: 14px;
}
QFrame#SettingsCard {
    background-color: #0D111A;
    border: 1px solid #1E2636;
    border-radius: 14px;
}
QFrame#ProfileCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #0F2040, stop:0.52 #0D111A, stop:1 #2E0B14);
    border: 1px solid #2A3548;
    border-radius: 16px;
}
QFrame#StateCard {
    background-color: #0D111A;
    border: 1px dashed #2A3446;
    border-radius: 14px;
}
QFrame#SkeletonCard {
    background-color: #0D111A;
    border: 1px solid #182030;
    border-radius: 12px;
}
QFrame#SkeletonBlock {
    background-color: #171E2B;
    border: none;
    border-radius: 8px;
}
QFrame#ChampCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2D2106, stop:0.58 #16140D, stop:1 #0D111A);
    border: 1px solid rgba(255, 184, 28, 0.58);
    border-radius: 12px;
}
QFrame#HeroCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0F2040, stop:0.56 #0D111A, stop:1 #240A12);
    border: 1px solid #263042;
    border-radius: 14px;
}
QFrame#LaunchPanel {
    background-color: #10151F;
    border: 1px solid rgba(30, 107, 255, 0.45);
    border-radius: 12px;
}
QFrame#RankRow {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 9px;
}
QFrame#RankRow:hover {
    background-color: #141B28;
    border-color: #263042;
}
QFrame#MatchRow {
    background-color: #0A0E16;
    border: 1px solid #1B2230;
    border-radius: 11px;
}
QFrame#MatchRow:hover {
    background-color: #0F141F;
    border-color: #2E384B;
}
QFrame#WinnerBox {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 rgba(255, 184, 28, 0.16),
        stop:1 rgba(255, 184, 28, 0.02));
    border: 1px solid rgba(255, 184, 28, 0.42);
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
    border-radius: 10px;
    padding: 7px 12px;
    color: #F5F7FA;
    font-size: 13px;
    min-height: 20px;
    selection-background-color: #1E6BFF;
}
QLineEdit:hover, QComboBox:hover {
    border-color: #333D4F;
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
    border: none;
    border-radius: 5px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 900;
}
QLabel#PlayerMetaPill {
    background-color: rgba(255, 255, 255, 0.10);
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.16);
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
)QSS");
}

} // namespace evw
