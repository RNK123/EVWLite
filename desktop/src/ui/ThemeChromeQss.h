#pragma once

#include <QString>

namespace evw {

// Top-level surfaces, navigation bar, typography, badges, stage overlays, and standard buttons.
inline QString themeChromeQss() {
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

/* ── Top navigation bar (hairline specular + deeper base) ── */
QWidget#TopBar {
    background-color: #090C12;
    border-top: 1px solid rgba(255, 255, 255, 0.08);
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
    background-color: rgba(30, 107, 255, 0.16);
    border: 1px solid rgba(76, 141, 255, 0.38);
    font-weight: 900;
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
QLabel#MutedLabelSm {
    color: #8A94A6;
    font-size: 12px;
}
QLabel#MutedLabelMd {
    color: #8A94A6;
    font-size: 13px;
}
QLabel#DimLabel {
    color: #5C6678;
}
QLabel#DimLabelSm {
    color: #5C6678;
    font-size: 11px;
}
QLabel#BodyText {
    color: #C3CAD6;
    font-size: 13px;
}
QLabel#BodyTextBold {
    color: #C3CAD6;
    font-size: 13px;
    font-weight: 800;
}
QLabel#GoldLabel {
    color: #FFB81C;
    font-weight: 800;
}
QLabel#GoldLabelMd {
    color: #FFB81C;
    font-size: 13px;
    font-weight: 800;
}
QLabel#GoldLabelLg {
    color: #FFB81C;
    font-size: 14px;
    font-weight: 800;
}
QLabel#ResultEventDate {
    color: #FFB81C;
    font-size: 13px;
    font-weight: 800;
    padding-left: 20px;
}
QLabel#StageTopTitle {
    color: #FFFFFF;
    font-size: 16px;
    font-weight: 900;
}
QLabel#StageTopTitleItalic {
    color: #FFFFFF;
    font-size: 15px;
    font-weight: 900;
    font-style: italic;
}
QLabel#LaunchHeading {
    color: #FFFFFF;
    font-size: 14px;
    font-weight: 900;
}
QLabel#MatchCardName {
    color: #F5F7FA;
    font-size: 13px;
    font-weight: 800;
}
QLabel#MatchCardNameSm {
    color: #F5F7FA;
    font-size: 12px;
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
    background-color: #141923;
    color: #C3CAD6;
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-top: 1px solid rgba(255, 255, 255, 0.14);
    border-radius: 11px;
    padding: 1px 9px;
    font-size: 11px;
    font-weight: 800;
}
QLabel#CountPill:hover {
    background-color: #1B2230;
    color: #F5F7FA;
    border-color: rgba(255, 255, 255, 0.18);
    border-top-color: rgba(255, 255, 255, 0.24);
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
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-bottom: 1px solid #1C2331;
}
QWidget#StageTopBar[playerMode="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
        stop:0 rgba(4, 6, 10, 232),
        stop:0.58 rgba(4, 6, 10, 118),
        stop:1 rgba(0, 0, 0, 0));
    border-top: 1px solid transparent;
    border-bottom: none;
}
QWidget#ErrorBanner {
    background-color: rgba(60, 8, 16, 236);
    border-bottom: 1px solid rgba(232, 17, 45, 0.6);
}
QLabel#ErrorBannerText {
    color: #FFB3BC;
    font-size: 12px;
    font-weight: 700;
    border: none;
    background: transparent;
}
QFrame#LoginBanner {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0D1A33, stop:0.5 #10141C, stop:1 #2A0A12);
    border: 1px solid #333D4F;
    border-radius: 14px;
}
QLabel#LoginBannerIcon {
    background-color: rgba(255, 255, 255, 0.08);
    border-radius: 21px;
}

/* ── Buttons ── */
QPushButton#PrimaryBtn {
    background-color: #E8112D;
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.14);
    border-top: 1px solid rgba(255, 255, 255, 0.20);
    border-radius: 10px;
    padding: 10px 20px;
    font-weight: 900;
    font-size: 13px;
    letter-spacing: 0.3px;
}
QPushButton#PrimaryBtn:hover {
    background-color: #FF3B4E;
    border-top-color: rgba(255, 255, 255, 0.30);
}
QPushButton#PrimaryBtn:pressed {
    background-color: #B00D22;
    border-top-color: rgba(255, 255, 255, 0.10);
}
QPushButton#PrimaryBtn:focus {
    border: 2px solid #FFB3BC;
}
QPushButton#PrimaryBtn:disabled {
    background-color: #3A0F18;
    color: #8A94A6;
    border-top-color: rgba(255, 255, 255, 0.06);
}
QPushButton#GlassBtn {
    background-color: rgba(255, 255, 255, 0.11);
    color: #FFFFFF;
    border: 1px solid rgba(255, 255, 255, 0.24);
    border-top: 1px solid rgba(255, 255, 255, 0.34);
    border-radius: 10px;
    padding: 10px 18px;
    font-weight: 800;
    font-size: 13px;
}
QPushButton#GlassBtn:hover {
    background-color: rgba(255, 255, 255, 0.20);
    border-color: rgba(255, 255, 255, 0.44);
    border-top-color: rgba(255, 255, 255, 0.56);
}
QPushButton#GlassBtn:pressed {
    background-color: rgba(255, 255, 255, 0.08);
    border-top-color: rgba(255, 255, 255, 0.18);
}
QPushButton#GlassBtn:focus {
    border: 2px solid #4C8DFF;
}
QPushButton#GoldBtn {
    background-color: #FFB81C;
    color: #06080C;
    border: 1px solid rgba(255, 255, 255, 0.30);
    border-top: 1px solid rgba(255, 255, 255, 0.46);
    border-radius: 10px;
    padding: 10px 20px;
    font-weight: 900;
    font-size: 13px;
}
QPushButton#GoldBtn:hover {
    background-color: #FFD15C;
    border-top-color: rgba(255, 255, 255, 0.58);
}
QPushButton#GoldBtn:pressed {
    background-color: #D99A0E;
    border-top-color: rgba(255, 255, 255, 0.18);
}
QPushButton#GoldBtn:focus {
    border: 2px solid #FFE7A3;
}
QPushButton#SecondaryBtn {
    background-color: #141923;
    color: #E6EAF0;
    border: 1px solid #2A3240;
    border-top: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 8px 15px;
    font-weight: 700;
    font-size: 12px;
}
QPushButton#SecondaryBtn:hover {
    background-color: #1B2230;
    border-color: #3D485C;
    border-top-color: rgba(255, 255, 255, 0.18);
    color: #FFFFFF;
}
QPushButton#SecondaryBtn:pressed {
    background-color: #10151F;
    border-top-color: rgba(255, 255, 255, 0.06);
}
QPushButton#SecondaryBtn:focus {
    border: 1px solid #1E6BFF;
}
QPushButton#DangerBtn {
    background-color: transparent;
    color: #FF6B7A;
    border: 1px solid rgba(232, 17, 45, 0.45);
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 10px;
    padding: 8px 15px;
    font-weight: 800;
    font-size: 12px;
}
QPushButton#DangerBtn:hover {
    background-color: rgba(232, 17, 45, 0.16);
    border-color: #FF3B4E;
    border-top-color: rgba(255, 255, 255, 0.16);
    color: #FFFFFF;
}
QPushButton#DangerBtn:pressed {
    background-color: rgba(232, 17, 45, 0.28);
    border-top-color: rgba(255, 255, 255, 0.06);
}
QPushButton#DangerBtn:focus {
    border: 2px solid #FF6B7A;
}

/* Segmented pills (filters) */
QPushButton#PillBtn {
    background-color: #10141C;
    color: #C3CAD6;
    border: 1px solid #232A37;
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 17px;
    padding: 7px 16px;
    font-weight: 800;
    font-size: 12px;
    min-height: 20px;
}
QPushButton#PillBtn:hover {
    background-color: #161B25;
    border-color: #333D4F;
    border-top-color: rgba(255, 255, 255, 0.16);
    color: #FFFFFF;
}
QPushButton#PillBtn:focus {
    border: 1px solid #1E6BFF;
}
QPushButton#PillBtn[active="true"] {
    background-color: #F5F7FA;
    border-color: #F5F7FA;
    border-top-color: #FFFFFF;
    color: #06080C;
    font-weight: 900;
}
QPushButton#SpoilerPill {
    background-color: #10141C;
    color: #8A94A6;
    border: 1px solid #232A37;
    border-top: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 17px;
    padding: 7px 15px;
    font-weight: 800;
    font-size: 12px;
    min-height: 20px;
}
QPushButton#SpoilerPill:hover {
    background-color: #161B25;
    border-color: #333D4F;
    border-top-color: rgba(255, 255, 255, 0.16);
    color: #FFFFFF;
}
QPushButton#SpoilerPill[active="true"] {
    background-color: rgba(30, 107, 255, 0.16);
    border-color: rgba(30, 107, 255, 0.55);
    border-top-color: rgba(76, 141, 255, 0.70);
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

/* ── Fight-card tier widgets (property selectors avoid inline QSS parsing) ── */
QFrame#TierBar {
    background-color: #333D4F;
    border: none;
    border-radius: 2px;
}
QFrame#TierBar[tier="main"] { background-color: #E8112D; }
QFrame#TierBar[tier="extended"] { background-color: #FFB81C; }
QFrame#TierBar[tier="prelim"] { background-color: #1E6BFF; }
QLabel#TierHeaderTitle {
    color: #FFFFFF;
    font-size: 17px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.9px;
}
QLabel#TierHeaderAccess {
    color: #7FB0FF;
    font-size: 13px;
    font-weight: 700;
    padding-left: 15px;
}
QLabel#TierHeaderAccess[tier="main"] { color: #FF6B7A; }
QLabel#TierHeaderAccess[tier="extended"] { color: #FFD15C; }
QFrame#HeroIncluded {
    background: rgba(6, 8, 12, 165);
    border-radius: 8px;
    border-left: 3px solid #333D4F;
    border-top: 1px solid rgba(255, 255, 255, 0.06);
}
QFrame#HeroIncluded[tier="main"] { border-left: 3px solid #E8112D; }
QFrame#HeroIncluded[tier="extended"] { border-left: 3px solid #FFB81C; }
QFrame#HeroIncluded[tier="prelim"] { border-left: 3px solid #1E6BFF; }
QLabel#HeroIncludedHead {
    color: #A3ACBB;
    font-size: 12px;
    font-weight: 900;
    font-style: italic;
    letter-spacing: 0.6px;
}
QLabel#HeroIncludedHead[tier="main"] { color: #FF4C63; }
QLabel#HeroIncludedHead[tier="extended"] { color: #FFD05E; }
QLabel#HeroIncludedHead[tier="prelim"] { color: #5E97FF; }
QLabel#HeroIncludedList {
    font-size: 13px;
    color: #E6EAF0;
}
QLabel#TileIncludedLabel {
    color: #7FB0FF;
    font-size: 12px;
    font-weight: 800;
}
QLabel#TileIncludedLabel[tier="main"] { color: #FF6B7A; }
QLabel#TileIncludedLabel[tier="extended"] { color: #FFD15C; }
QFrame#TierSep {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 rgba(51, 61, 79, 46), stop:1 #0D1118);
    border: 1px solid rgba(51, 61, 79, 120);
    border-top: 4px solid rgb(51, 61, 79);
    border-radius: 12px;
}
QFrame#TierSep[tier="main"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 rgba(232, 17, 45, 46), stop:1 #0D1118);
    border: 1px solid rgba(232, 17, 45, 120);
    border-top: 4px solid rgb(232, 17, 45);
}
QFrame#TierSep[tier="extended"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 rgba(255, 184, 28, 46), stop:1 #0D1118);
    border: 1px solid rgba(255, 184, 28, 120);
    border-top: 4px solid rgb(255, 184, 28);
}
QFrame#TierSep[tier="prelim"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 rgba(30, 107, 255, 46), stop:1 #0D1118);
    border: 1px solid rgba(30, 107, 255, 120);
    border-top: 4px solid rgb(30, 107, 255);
}
QFrame#TierSep:hover {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 rgba(51, 61, 79, 90), stop:1 #12161E);
    border-color: rgba(76, 141, 255, 140);
}
QLabel#TierSepTitle {
    font-size: 17px;
    font-weight: 900;
    font-style: italic;
    color: #FFFFFF;
}
QLabel#TierSepCount {
    font-size: 13px;
    font-weight: 800;
    color: #A3ACBB;
}
QLabel#TierSepCount[tier="main"] { color: #FF596E; }
QLabel#TierSepCount[tier="extended"] { color: #FFD466; }
QLabel#TierSepCount[tier="prelim"] { color: #6AA0FF; }
QLabel#TierSepAccess {
    font-size: 12px;
    color: #C3CAD6;
}
)QSS");
}

} // namespace evw
