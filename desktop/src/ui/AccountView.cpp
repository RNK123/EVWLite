#include "ui/AccountView.h"
#include "data/AppUpdater.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace evw {

namespace {
constexpr int kMaxContentWidth = 780;
const char* kAntiSpoilerKey = "results/antiSpoiler";

QPixmap profileAvatar(bool connected) {
    constexpr int d = 72;
    constexpr qreal dpr = 2.0;
    QPixmap pm(static_cast<int>(d * dpr), static_cast<int>(d * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r(3, 3, d - 6, d - 6);
    p.setPen(Qt::NoPen);
    p.setBrush(pal::surfaceAlt());
    p.drawEllipse(r);
    QConicalGradient ring(r.center(), 90);
    ring.setColorAt(0.0, pal::east());
    ring.setColorAt(0.5, pal::west());
    ring.setColorAt(1.0, pal::east());
    p.setPen(QPen(connected ? QBrush(ring) : QBrush(pal::borderStrong()), 3.0));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(r);
    const QPixmap icon = renderVectorIconPixmap(UiIcon::User, connected ? pal::text() : pal::muted(), 34);
    p.drawPixmap(QPointF((d - 34) / 2.0, (d - 34) / 2.0), icon);
    return pm;
}

QFrame* makeSettingsCard(QWidget* parent, const QString& title, UiIcon icon, QVBoxLayout** bodyOut) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("SettingsCard"));
    card->setStyleSheet(QStringLiteral(
        "QFrame#SettingsCard { border-top: 1px solid %1; }")
        .arg(pal::borderSpecular().name(QColor::HexArgb)));
    auto* v = new QVBoxLayout(card);
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(14);
    auto* head = new QHBoxLayout();
    head->setSpacing(10);
    auto* ic = new QLabel(card);
    ic->setFixedSize(18, 18);
    ic->setPixmap(renderVectorIconPixmap(icon, pal::eastBright(), 18));
    auto* t = new QLabel(title.toUpper(), card);
    t->setObjectName(QStringLiteral("SectionTitle"));
    head->addWidget(ic, 0, Qt::AlignVCenter);
    head->addWidget(t, 0, Qt::AlignVCenter);
    head->addStretch(1);
    v->addLayout(head);
    *bodyOut = v;
    return card;
}

QWidget* makeSettingRow(QWidget* parent, const QString& title, const QString& desc, QWidget* trailing) {
    auto* row = new QWidget(parent);
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(16);
    auto* col = new QVBoxLayout();
    col->setSpacing(2);
    auto* t = new QLabel(title, row);
    t->setObjectName(QStringLiteral("SettingTitle"));
    col->addWidget(t);
    if (!desc.isEmpty()) {
        auto* d = new QLabel(desc, row);
        d->setObjectName(QStringLiteral("SettingDesc"));
        d->setWordWrap(true);
        col->addWidget(d);
    }
    h->addLayout(col, 1);
    if (trailing) {
        trailing->setParent(row);
        h->addWidget(trailing, 0, Qt::AlignVCenter);
    }
    return row;
}

QFrame* makeDivider(QWidget* parent) {
    auto* d = new QFrame(parent);
    d->setObjectName(QStringLiteral("Divider"));
    return d;
}
} // namespace

bool AccountView::antiSpoilerDefault() {
    return QSettings().value(QLatin1String(kAntiSpoilerKey), true).toBool();
}

AccountView::AccountView(AppUpdater* updater, QWidget* parent)
    : QWidget(parent), m_updater(updater) {
    setObjectName(QStringLiteral("AccountRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    installSmoothScroll(scroll);
    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("ScrollContent"));
    auto* outer = new QHBoxLayout(content);
    outer->setContentsMargins(28, 26, 28, 32);
    auto* colWrap = new QWidget(content);
    colWrap->setMaximumWidth(kMaxContentWidth);
    auto* col = new QVBoxLayout(colWrap);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(18);
    outer->addStretch(1);
    outer->addWidget(colWrap, 100);
    outer->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll);

    col->addWidget(makePageHeader(QStringLiteral("COMPTE"),
                                  QStringLiteral("Ta connexion EVW Sports, tes préférences et l'aide."),
                                  colWrap));

    // ── Profile card ──
    auto* profile = new QFrame(colWrap);
    profile->setObjectName(QStringLiteral("ProfileCard"));
    profile->setStyleSheet(QStringLiteral(
        "QFrame#ProfileCard { border-top: 1px solid %1; }")
        .arg(pal::borderSpecular().name(QColor::HexArgb)));
    auto* ph = new QHBoxLayout(profile);
    ph->setContentsMargins(22, 22, 22, 22);
    ph->setSpacing(18);
    m_avatar = new QLabel(profile);
    m_avatar->setFixedSize(72, 72);
    ph->addWidget(m_avatar, 0, Qt::AlignVCenter);

    auto* info = new QVBoxLayout();
    info->setSpacing(5);
    m_statusBadge = makeCompactPill(QString(), QStringLiteral("AccountStatusBadge"), profile, 22);
    m_statusTitle = new QLabel(profile);
    m_statusTitle->setObjectName(QStringLiteral("HeroTitle"));
    m_statusDesc = new QLabel(profile);
    m_statusDesc->setObjectName(QStringLiteral("MutedLabel"));
    m_statusDesc->setWordWrap(true);
    info->addWidget(m_statusBadge, 0, Qt::AlignLeft);
    info->addWidget(m_statusTitle);
    info->addWidget(m_statusDesc);
    ph->addLayout(info, 1);

    auto* btnCol = new QVBoxLayout();
    btnCol->setSpacing(8);
    m_signInBtn = new QPushButton(QStringLiteral("Se connecter"), profile);
    m_signInBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    m_signInBtn->setCursor(Qt::PointingHandCursor);
    m_signInBtn->setIcon(makeVectorIcon(UiIcon::User, Qt::white, 15));
    m_signInBtn->setIconSize(QSize(15, 15));
    m_signOutBtn = new QPushButton(QStringLiteral("Se déconnecter"), profile);
    m_signOutBtn->setObjectName(QStringLiteral("DangerBtn"));
    m_signOutBtn->setCursor(Qt::PointingHandCursor);
    m_signOutBtn->setIcon(makeVectorIcon(UiIcon::LogOut, pal::westBright(), 15));
    m_signOutBtn->setIconSize(QSize(15, 15));
    btnCol->addWidget(m_signInBtn);
    btnCol->addWidget(m_signOutBtn);
    ph->addLayout(btnCol);
    col->addWidget(profile);

    connect(m_signInBtn, &QPushButton::clicked, this, &AccountView::signInRequested);
    connect(m_signOutBtn, &QPushButton::clicked, this, &AccountView::signOutRequested);

    // ── Preferences ──
    QVBoxLayout* prefBody = nullptr;
    auto* prefs = makeSettingsCard(colWrap, QStringLiteral("Préférences"), UiIcon::Settings, &prefBody);
    m_spoilerToggle = new ToggleSwitch();
    m_spoilerToggle->setCheckedImmediate(m_settings.value(QLatin1String(kAntiSpoilerKey), true).toBool());
    prefBody->addWidget(makeSettingRow(prefs, QStringLiteral("Anti-spoiler"),
        QStringLiteral("Masque vainqueurs et scores dans Résultats jusqu'à ce que tu cliques sur « Révéler »."),
        m_spoilerToggle));
    connect(m_spoilerToggle, &QAbstractButton::toggled, this, [this](bool on) {
        m_settings.setValue(QLatin1String(kAntiSpoilerKey), on);
        emit antiSpoilerDefaultChanged(on);
    });
    prefBody->addWidget(makeDivider(prefs));
    m_autoUpdateToggle = new ToggleSwitch();
    m_autoUpdateToggle->setCheckedImmediate(AppUpdater::autoCheckEnabled());
    prefBody->addWidget(makeSettingRow(prefs, QStringLiteral("Mises à jour automatiques"),
        QStringLiteral("Vérifie automatiquement les nouvelles versions sur GitHub au démarrage."),
        m_autoUpdateToggle));
    connect(m_autoUpdateToggle, &QAbstractButton::toggled, this, [](bool on) {
        AppUpdater::setAutoCheckEnabled(on);
    });
    col->addWidget(prefs);

    // ── Updates ──
    QVBoxLayout* updBody = nullptr;
    auto* updCard = makeSettingsCard(colWrap, QStringLiteral("Mises à jour"), UiIcon::Download, &updBody);
    auto* updRow = new QWidget(updCard);
    auto* uh = new QHBoxLayout(updRow);
    uh->setContentsMargins(0, 0, 0, 0);
    uh->setSpacing(12);
    auto* uCol = new QVBoxLayout();
    uCol->setSpacing(4);
    auto* uTitle = new QLabel(QStringLiteral("Version installée : v%1")
                                  .arg(QApplication::applicationVersion()), updRow);
    uTitle->setObjectName(QStringLiteral("SettingTitle"));
    auto* uStatusRow = new QHBoxLayout();
    uStatusRow->setContentsMargins(0, 0, 0, 0);
    uStatusRow->setSpacing(6);
    m_updateStatusIcon = new QLabel(updRow);
    m_updateStatusIcon->setFixedSize(16, 16);
    m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::Info, pal::muted(), 15));
    m_updateStatusLbl = new QLabel(
        QStringLiteral("Clique sur « Vérifier » pour rechercher une nouvelle release."), updRow);
    m_updateStatusLbl->setObjectName(QStringLiteral("SettingDesc"));
    m_updateStatusLbl->setWordWrap(true);
    uStatusRow->addWidget(m_updateStatusIcon, 0, Qt::AlignTop);
    uStatusRow->addWidget(m_updateStatusLbl, 1, Qt::AlignVCenter);
    m_updateProgress = new QProgressBar(updRow);
    m_updateProgress->setObjectName(QStringLiteral("UpdateProgress"));
    m_updateProgress->setRange(0, 100);
    m_updateProgress->setTextVisible(false);
    m_updateProgress->setVisible(false);
    uCol->addWidget(uTitle);
    uCol->addLayout(uStatusRow);
    uCol->addWidget(m_updateProgress);
    uh->addLayout(uCol, 1);

    m_updateNotesBtn = new QPushButton(QStringLiteral("Notes"), updRow);
    m_updateNotesBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    m_updateNotesBtn->setCursor(Qt::PointingHandCursor);
    m_updateNotesBtn->setVisible(false);

    m_updateActionBtn = new QPushButton(QStringLiteral("Vérifier"), updRow);
    m_updateActionBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    m_updateActionBtn->setCursor(Qt::PointingHandCursor);
    m_updateActionBtn->setIcon(makeVectorIcon(UiIcon::Download, pal::text(), 14));

    uh->addWidget(m_updateNotesBtn, 0, Qt::AlignVCenter);
    uh->addWidget(m_updateActionBtn, 0, Qt::AlignVCenter);
    updBody->addWidget(updRow);
    col->addWidget(updCard);

    if (m_updater) {
        connect(m_updater, &AppUpdater::stateChanged, this, [this]() { syncUpdateUi(); });
        connect(m_updater, &AppUpdater::statusChanged, this, [this]() { syncUpdateUi(); });
        connect(m_updater, &AppUpdater::progressChanged, this, [this](int pct, qint64, qint64) {
            m_updateProgress->setValue(pct);
            m_updateStatusLbl->setText(
                QStringLiteral("Téléchargement de v%1… %2 %")
                    .arg(m_updater->latestRelease().version)
                    .arg(pct));
        });
        connect(m_updateActionBtn, &QPushButton::clicked, this, [this]() {
            if (!m_updater) return;
            const auto st = m_updater->state();
            if (st == AppUpdater::State::UpdateAvailable) {
                if (m_updater->selectedAsset().has_value()) {
                    m_updater->downloadAndInstall();
                } else if (!m_updater->latestRelease().htmlUrl.isEmpty()) {
                    QDesktopServices::openUrl(QUrl(m_updater->latestRelease().htmlUrl));
                }
            } else if (st == AppUpdater::State::Downloading) {
                m_updater->cancel();
            } else {
                m_updater->checkForUpdates(true);
            }
        });
        connect(m_updateNotesBtn, &QPushButton::clicked, this, [this]() {
            if (m_updater && !m_updater->latestRelease().htmlUrl.isEmpty()) {
                QDesktopServices::openUrl(QUrl(m_updater->latestRelease().htmlUrl));
            }
        });
        syncUpdateUi();
    }

    // ── Data ──
    QVBoxLayout* dataBody = nullptr;
    auto* data = makeSettingsCard(colWrap, QStringLiteral("Données"), UiIcon::Refresh, &dataBody);
    auto* refreshBtn = new QPushButton(QStringLiteral("Actualiser"));
    refreshBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    refreshBtn->setCursor(Qt::PointingHandCursor);
    refreshBtn->setIcon(makeVectorIcon(UiIcon::Refresh, pal::text(), 14));
    dataBody->addWidget(makeSettingRow(data, QStringLiteral("Actualiser les données"),
        QStringLiteral("Recharge cartes, classements et résultats depuis evwsports.com."), refreshBtn));
    dataBody->addWidget(makeDivider(data));

    auto* cacheWrap = new QWidget();
    auto* cw = new QHBoxLayout(cacheWrap);
    cw->setContentsMargins(0, 0, 0, 0);
    cw->setSpacing(10);
    m_cacheFeedback = new QLabel(QStringLiteral("Cache vidé ✓"), cacheWrap);
    m_cacheFeedback->setObjectName(QStringLiteral("CacheFeedback"));
    m_cacheFeedback->setVisible(false);
    auto* cacheBtn = new QPushButton(QStringLiteral("Vider le cache"), cacheWrap);
    cacheBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    cacheBtn->setCursor(Qt::PointingHandCursor);
    cacheBtn->setIcon(makeVectorIcon(UiIcon::Trash, pal::text(), 14));
    cw->addWidget(m_cacheFeedback);
    cw->addWidget(cacheBtn);
    dataBody->addWidget(makeSettingRow(data, QStringLiteral("Vider le cache du lecteur"),
        QStringLiteral("Libère de l'espace et corrige les flux bloqués. Ta connexion est conservée."), cacheWrap));
    connect(refreshBtn, &QPushButton::clicked, this, &AccountView::refreshAllRequested);
    m_feedbackTimer = new QTimer(this);
    m_feedbackTimer->setSingleShot(true);
    m_feedbackTimer->setInterval(2600);
    connect(m_feedbackTimer, &QTimer::timeout, this, [this]() {
        if (m_cacheFeedback) m_cacheFeedback->setVisible(false);
    });
    connect(cacheBtn, &QPushButton::clicked, this, [this]() {
        emit clearCacheRequested();
        m_cacheFeedback->setVisible(true);
        m_feedbackTimer->start();
    });
    col->addWidget(data);

    // ── Keyboard shortcuts ──
    QVBoxLayout* keysBody = nullptr;
    auto* keys = makeSettingsCard(colWrap, QStringLiteral("Raccourcis du lecteur"), UiIcon::Keyboard, &keysBody);
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);
    const QVector<QPair<QString, QString>> shortcuts = {
        {QStringLiteral("Espace / K"), QStringLiteral("Lecture / pause")},
        {QStringLiteral("F / F11"), QStringLiteral("Plein écran")},
        {QStringLiteral("M"), QStringLiteral("Couper le son")},
        {QStringLiteral("← / →"), QStringLiteral("Reculer / avancer 5 s")},
        {QStringLiteral("J / L"), QStringLiteral("Reculer / avancer 10 s")},
        {QStringLiteral("↑ / ↓"), QStringLiteral("Volume")},
        {QStringLiteral("< / >"), QStringLiteral("Vitesse de lecture")},
        {QStringLiteral("Ctrl+1…4"), QStringLiteral("Changer d'onglet")},
        {QStringLiteral("Ctrl+F"), QStringLiteral("Rechercher")},
        {QStringLiteral("Échap"), QStringLiteral("Quitter plein écran / Retour")},
    };
    for (int i = 0; i < shortcuts.size(); ++i) {
        const int r = i / 2;
        const int c = (i % 2) * 2;
        auto* cap = makeCompactPill(shortcuts[i].first, QStringLiteral("KeyCap"), keys, 24);
        auto* lbl = new QLabel(shortcuts[i].second, keys);
        lbl->setObjectName(QStringLiteral("SettingDesc"));
        grid->addWidget(cap, r, c, Qt::AlignLeft | Qt::AlignVCenter);
        grid->addWidget(lbl, r, c + 1, Qt::AlignLeft | Qt::AlignVCenter);
    }
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    keysBody->addLayout(grid);
    col->addWidget(keys);

    // ── About ──
    QVBoxLayout* aboutBody = nullptr;
    auto* about = makeSettingsCard(colWrap, QStringLiteral("À propos"), UiIcon::Info, &aboutBody);
    auto* aboutLbl = new QLabel(QStringLiteral(
        "<b>EVWLite %1</b> — client natif rapide et léger pour East vs West &amp; King of the Table.<br>"
        "<span style='color:#8A94A6;'>Application non officielle. Les vidéos et données proviennent de "
        "live.evwsports.com et evwsports.com.</span>").arg(QApplication::applicationVersion()), about);
    aboutLbl->setObjectName(QStringLiteral("BodyText"));
    aboutLbl->setWordWrap(true);
    aboutLbl->setTextFormat(Qt::RichText);
    aboutBody->addWidget(aboutLbl);
    col->addWidget(about);
    col->addStretch(1);

    setAuthState(false, false);
}

void AccountView::setAuthState(bool known, bool loggedIn) {
    if (m_authInitialized && m_lastAuthKnown == known && m_lastAuthLoggedIn == loggedIn) {
        return;
    }
    const bool prevConnected = m_authInitialized && m_lastAuthKnown && m_lastAuthLoggedIn;
    m_authInitialized = true;
    m_lastAuthKnown = known;
    m_lastAuthLoggedIn = loggedIn;

    const bool connected = known && loggedIn;
    m_avatar->setPixmap(profileAvatar(connected));
    if (connected) {
        m_statusBadge->setText(QStringLiteral("● CONNECTÉ"));
        m_statusTitle->setText(QStringLiteral("Compte EVW Sports"));
        m_statusDesc->setText(QStringLiteral("Tes PPV et replays achetés sont accessibles depuis l'Accueil."));
    } else {
        m_statusBadge->setText(known ? QStringLiteral("NON CONNECTÉ") : QStringLiteral("VÉRIFICATION…"));
        m_statusTitle->setText(QStringLiteral("Connecte-toi"));
        m_statusDesc->setText(QStringLiteral("Utilise ton compte live.evwsports.com pour regarder les directs PPV et replays."));
    }
    if (!m_statusBadge->property("connected").isValid() || prevConnected != connected) {
        m_statusBadge->setProperty("connected", connected);
        repolishWidget(m_statusBadge);
    }
    m_signInBtn->setVisible(!connected);
    m_signOutBtn->setVisible(connected);
}

void AccountView::syncUpdateUi() {
    if (!m_updater) return;
    const auto st = m_updater->state();
    const QString msg = m_updater->statusMessage();
    const bool hasReleaseUrl = !m_updater->latestRelease().htmlUrl.isEmpty();

    if (!msg.isEmpty()) {
        m_updateStatusLbl->setText(msg);
    } else {
        m_updateStatusLbl->setText(
            QStringLiteral("Mises à jour distribuées via GitHub Releases (vérification SHA-256)."));
    }

    const bool busy = (st == AppUpdater::State::Checking
                       || st == AppUpdater::State::Verifying
                       || st == AppUpdater::State::Installing);
    m_updateProgress->setVisible(st == AppUpdater::State::Downloading
                                 || st == AppUpdater::State::Verifying
                                 || st == AppUpdater::State::Installing);
    if (st == AppUpdater::State::Verifying || st == AppUpdater::State::Installing) {
        m_updateProgress->setRange(0, 0);
    } else {
        m_updateProgress->setRange(0, 100);
        m_updateProgress->setValue(m_updater->progressPercent());
    }

    m_updateNotesBtn->setVisible(hasReleaseUrl
                                 && (st == AppUpdater::State::UpdateAvailable
                                     || st == AppUpdater::State::Downloading
                                     || st == AppUpdater::State::Error));
    m_updateActionBtn->setEnabled(!busy);

    const int stInt = static_cast<int>(st);
    if (m_updateStatusIcon && m_lastUpdateStatusIconState != stInt) {
        m_lastUpdateStatusIconState = stInt;
        if (st == AppUpdater::State::UpToDate) {
            m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::CheckCircle, pal::successBright(), 15));
        } else if (st == AppUpdater::State::Checking
                   || st == AppUpdater::State::Downloading
                   || st == AppUpdater::State::Verifying
                   || st == AppUpdater::State::Installing) {
            m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::Clock, pal::eastBright(), 15));
        } else if (st == AppUpdater::State::Error) {
            m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::Warning, pal::westBright(), 15));
        } else if (st == AppUpdater::State::UpdateAvailable) {
            m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::Download, pal::gold(), 15));
        } else {
            m_updateStatusIcon->setPixmap(renderVectorIconPixmap(UiIcon::Info, pal::muted(), 15));
        }
    }

    QString targetObj;
    if (st == AppUpdater::State::UpdateAvailable) {
        targetObj = QStringLiteral("PrimaryBtn");
        m_updateActionBtn->setText(QStringLiteral("Mettre à jour"));
        m_updateActionBtn->setIcon(makeVectorIcon(UiIcon::Download, Qt::white, 14));
    } else if (st == AppUpdater::State::Downloading) {
        targetObj = QStringLiteral("DangerBtn");
        m_updateActionBtn->setText(QStringLiteral("Annuler"));
        m_updateActionBtn->setIcon(makeVectorIcon(UiIcon::Close, pal::westBright(), 14));
    } else if (st == AppUpdater::State::Checking) {
        targetObj = QStringLiteral("SecondaryBtn");
        m_updateActionBtn->setText(QStringLiteral("Vérification…"));
        m_updateActionBtn->setIcon(makeVectorIcon(UiIcon::Refresh, pal::muted(), 14));
    } else {
        targetObj = QStringLiteral("SecondaryBtn");
        m_updateActionBtn->setText(QStringLiteral("Vérifier"));
        m_updateActionBtn->setIcon(makeVectorIcon(UiIcon::Refresh, pal::text(), 14));
    }
    if (m_lastUpdateActionObj != targetObj) {
        m_lastUpdateActionObj = targetObj;
        m_updateActionBtn->setObjectName(targetObj);
        repolishWidget(m_updateActionBtn);
    }
}

} // namespace evw
