#include "ui/LivePortalView.h"
#include "data/EvwRepository.h"
#include "ui/EventNativeWidget.h"
#include "ui/Motion.h"
#include "ui/PlayerControlBar.h"
#include "ui/PortalBridgeHelpers.h"
#include "ui/PortalCatalogWidget.h"
#include "ui/UiUtils.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <utility>

namespace evw {

void LivePortalView::pollBridgeSnapshot() {
    if (!m_webView || !m_webView->page() || m_pollInFlight) return;
    m_pollInFlight = true;
    QPointer<LivePortalView> self(this);
    const bool playerFastPath = (m_mode == Mode::Player && m_playerState.hasVideo);
    const bool forceFullPoll = (m_mode == Mode::Login) || (m_logoutConfirmCount > 0) || (m_loginConfirmCount > 0);
    const QString script = playerFastPath
        ? QStringLiteral("window.__evwBridge ? window.__evwBridge.playerSnapshotIfChanged() : ''")
        : (forceFullPoll
               ? QStringLiteral("window.__evwBridge ? window.__evwBridge.snapshot() : ''")
               : QStringLiteral("window.__evwBridge ? window.__evwBridge.snapshotIfChanged() : ''"));
    m_webView->page()->runJavaScript(script, [this, self, playerFastPath](const QVariant& res) {
        if (!self) return;
        m_pollInFlight = false;
        const QString raw = res.toString();
        if (raw.isEmpty()) return;
        const auto doc = QJsonDocument::fromJson(raw.toUtf8());
        if (!doc.isObject()) return;
        const auto root = doc.object();

        if (!playerFastPath) {
            // Catalog
            const auto catObj = root.value(QStringLiteral("catalog")).toObject();
            PortalCatalog cat = parsePortalCatalogJson(catObj, true);

            const qint64 sinceInit = QDateTime::currentMSecsSinceEpoch() - m_initTimestampMs;
            const bool partialHydration = (cat.sections.size() < m_catalog.sections.size()) && (sinceInit < 7000);
            if ((cat.sections.isEmpty() || partialHydration) && !m_catalog.sections.isEmpty()) {
                cat.sections = m_catalog.sections;
                cat.loading = false;
            }
            if (!cat.authKnown) {
                cat.loggedIn = m_catalog.loggedIn;
                cat.authKnown = m_catalog.authKnown;
                m_logoutConfirmCount = 0;
            } else if (m_catalog.loggedIn && !cat.loggedIn) {
                m_logoutConfirmCount++;
                if (m_logoutConfirmCount < 3) {
                    cat.loggedIn = true;
                }
            } else {
                m_logoutConfirmCount = 0;
            }
            const QString sig = effectiveCatalogSignature(cat);
            if (sig != m_lastCatalogSignature) {
                m_lastCatalogSignature = sig;
                if (m_repo && !cat.sections.isEmpty() && !partialHydration) {
                    const QByteArray rawJson = QJsonDocument(catObj).toJson(QJsonDocument::Compact);
                    m_repo->saveJsonAsync(QStringLiteral("portal_catalog"), rawJson);
                }
                m_catalog = cat;
                m_catalogWidget->setCatalog(cat);
            }
            publishAuthState();
            if (m_mode == Mode::Catalog && cat.authKnown && m_logoutConfirmCount == 0 && m_loginConfirmCount == 0 &&
                (cat.sections.size() >= 2 || sinceInit >= 8000)) {
                if (m_pollTimer->interval() != 3000) m_pollTimer->setInterval(3000);
            }
            if (m_mode == Mode::Login && cat.authKnown && !cat.loggedIn) {
                m_seenLoggedOutInLogin = true;
                m_loginConfirmCount = 0;
            }
            if (m_mode == Mode::Login && m_seenLoggedOutInLogin && cat.authKnown && cat.loggedIn && !cat.hasSignInModal) {
                m_loginConfirmCount++;
                if (m_loginConfirmCount >= 2) {
                    m_seenLoggedOutInLogin = false;
                    m_loginConfirmCount = 0;
                    setMode(Mode::Catalog);
                }
            } else {
                m_loginConfirmCount = 0;
            }

            // Dialog (compare parsed fields instead of re-serializing JSON every tick)
            const auto dObj = root.value(QStringLiteral("dialog")).toObject();
            const PortalDialogState nextDialog = parsePortalDialogJson(dObj);
            if (hasPortalDialogChanged(m_dialogState, nextDialog)) {
                m_dialogState = nextDialog;
                if (m_mode == Mode::EventNative) {
                    m_eventWidget->setState(m_selectedTile, m_dialogState, m_catalog.loggedIn);
                }
            }
        }

        // Player
        const auto pObj = playerFastPath ? root : root.value(QStringLiteral("player")).toObject();
        PlayerState st = parsePlayerStateJson(pObj);

        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if ((m_mode == Mode::EventNative || m_mode == Mode::Player) && st.hasVideo) {
            if (!m_audioAppliedForVideo) {
                m_audioAppliedForVideo = true;
                m_lastUserAudioCmdMs = nowMs;
                applySavedAudioToPlayer();
                const qint64 applyStamp = nowMs;
                QTimer::singleShot(450, this, [this, applyStamp]() {
                    if (m_mode == Mode::Player && m_playerState.hasVideo && m_lastUserAudioCmdMs == applyStamp) {
                        applySavedAudioToPlayer();
                    }
                });
            }
            const bool inAudioGrace = (nowMs - m_lastUserAudioCmdMs) < 500;
            if (inAudioGrace) {
                st.muted = m_savedMuted;
                st.volume = m_savedVolume;
            } else {
                const bool jsAudioChanged =
                    (st.muted != m_savedMuted) ||
                    (static_cast<int>(std::lround(st.volume * 100.0)) != static_cast<int>(std::lround(m_savedVolume * 100.0)));
                if (jsAudioChanged) {
                    m_savedMuted = st.muted;
                    if (st.volume > 0.005) {
                        m_savedVolume = st.volume;
                        m_lastNonZeroVolume = st.volume;
                    } else if (!st.muted) {
                        m_savedVolume = 0.0;
                    }
                    if (m_saveAudioTimer) m_saveAudioTimer->start();
                }
            }
        } else {
            st.muted = m_savedMuted;
            st.volume = m_savedVolume;
        }

        const bool wasPaused = m_playerState.paused;
        const bool stateChanged = hasPlayerStateChanged(m_playerState, st);
        m_playerState = st;

        const qint64 jsActivity = static_cast<qint64>(pObj.value(QStringLiteral("lastActivityMs")).toDouble());
        if (jsActivity > m_lastJsActivityMs) {
            m_lastJsActivityMs = jsActivity;
            if (m_mode == Mode::Player && st.hasVideo) {
                revealPlayerControls();
            }
        }

        if ((m_mode == Mode::EventNative || m_mode == Mode::Player) && st.hasVideo) {
            if (!m_playerOnlyApplied) {
                m_playerOnlyApplied = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(true);"));
            }
            if (!m_autoPlaySent) {
                m_autoPlaySent = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.ensurePlaying();"));
            }
            if (m_mode == Mode::EventNative) {
                setMode(Mode::Player);
                revealPlayerControls();
            } else if (wasPaused != st.paused) {
                if (st.paused) {
                    revealPlayerControls();
                } else {
                    m_controlsHideTimer->start();
                }
            }
            if (stateChanged) {
                m_liveBadge->setVisible(st.isLive);
                m_playerBar->updateState(st);
                if (m_playerBar->height() != m_playerBar->sizeHint().height()) {
                    layoutStageOverlays();
                }
            }
        } else if (m_mode == Mode::Player) {
            m_audioAppliedForVideo = false;
            if (m_playerOnlyApplied) {
                m_playerOnlyApplied = false;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setPlayerOnly(false);"));
            }
            if (!m_controlsVisible) {
                m_controlsVisible = true;
                runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.setCursorHidden(false);"));
            }
            m_controlsHideTimer->stop();
            m_stageTopBar->setVisible(true);
            m_liveBadge->setVisible(false);
            m_playerBar->setVisible(false);
        }
    });
}

void LivePortalView::applyFullscreenState(bool enter) {
    m_isFullscreen = enter;
    m_playerBar->setFullscreenState(m_isFullscreen);
    if (m_stageFsBtn) {
        m_stageFsBtn->setText(m_isFullscreen ? QStringLiteral("Quitter plein écran") : QStringLiteral("Plein écran"));
        m_stageFsBtn->setIcon(makeVectorIcon(
            m_isFullscreen ? UiIcon::FullscreenExit : UiIcon::FullscreenEnter,
            QColor(0xFF, 0xFF, 0xFF), 14));
        m_stageFsBtn->setToolTip(m_isFullscreen
            ? QStringLiteral("Quitter le plein écran (F11 / Échap)")
            : QStringLiteral("Basculer en plein écran (F11)"));
    }
    emit fullscreenRequested(m_isFullscreen);
    if (m_mode == Mode::Player && m_playerState.hasVideo) {
        revealPlayerControls();
    } else {
        m_stageTopBar->setVisible(!m_isFullscreen);
        layoutStageOverlays();
    }
}

void LivePortalView::toggleFullscreen() {
    applyFullscreenState(!m_isFullscreen);
}

void LivePortalView::exitFullscreenIfActive() {
    if (m_isFullscreen) {
        applyFullscreenState(false);
    }
}

void LivePortalView::handleFullScreenRequest(QWebEngineFullScreenRequest request) {
    request.accept();
    applyFullscreenState(request.toggleOn());
}

void LivePortalView::loadAudioPrefs() {
    QSettings settings;
    const double vol = settings.value(QStringLiteral("player/volume"), 1.0).toDouble();
    m_savedVolume = std::clamp(std::isfinite(vol) ? vol : 1.0, 0.0, 1.0);
    const double fallbackLast = (m_savedVolume > 0.005) ? m_savedVolume : 1.0;
    const double lastNz = settings.value(QStringLiteral("player/lastNonZeroVolume"), fallbackLast).toDouble();
    m_lastNonZeroVolume = std::clamp(std::isfinite(lastNz) && lastNz > 0.005 ? lastNz : fallbackLast, 0.01, 1.0);
    m_savedMuted = settings.value(QStringLiteral("player/muted"), false).toBool() || m_savedVolume <= 0.005;
}

void LivePortalView::saveAudioPrefs() {
    QSettings settings;
    settings.setValue(QStringLiteral("player/volume"), m_savedVolume);
    settings.setValue(QStringLiteral("player/lastNonZeroVolume"), m_lastNonZeroVolume);
    settings.setValue(QStringLiteral("player/muted"), m_savedMuted);
}

void LivePortalView::applySavedAudioToPlayer() {
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.applyAudioState(%1, %2, %3);")
              .arg(m_savedVolume, 0, 'f', 4)
              .arg(m_savedMuted ? QStringLiteral("true") : QStringLiteral("false"))
              .arg(m_lastNonZeroVolume, 0, 'f', 4));
}

void LivePortalView::runJs(const QString& js) {
    if (m_webView && m_webView->page()) {
        m_webView->page()->runJavaScript(js);
    }
}

void LivePortalView::dispatchOpenTile(const PortalTile& tile) {
    const QString quotedTitle = QString::fromUtf8(
        QJsonDocument(QJsonArray{tile.title}).toJson(QJsonDocument::Compact)).mid(1);
    const QString jsTitle = quotedTitle.left(quotedTitle.size() - 1);
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.openTile(%1, %2, %3);")
              .arg(tile.sectionIdx).arg(tile.tileIdx).arg(jsTitle));
}

void LivePortalView::publishAuthState() {
    const int code = (m_catalog.authKnown ? 2 : 0) | (m_catalog.loggedIn ? 1 : 0);
    if (code == m_lastAuthPublished) return;
    m_lastAuthPublished = code;
    emit authStateChanged(m_catalog.authKnown, m_catalog.loggedIn);
}

void LivePortalView::returnToCatalog() {
    m_hasPendingTile = false;
    m_playerState = PlayerState{};
    m_dialogState = PortalDialogState{};
    runJs(QStringLiteral("window.__evwBridge && window.__evwBridge.goHome();"));
    setMode(Mode::Catalog);
}

void LivePortalView::setCatalogSearch(const QString& query) {
    m_catalogWidget->setSearchQuery(query);
    if (!query.trimmed().isEmpty() && m_mode == Mode::EventNative) {
        returnToCatalog();
    }
}

void LivePortalView::refreshPortal() {
    ensureInitialized();
    m_hasPendingTile = false;
    if (m_mode == Mode::Catalog && m_webView) m_webView->setUrl(QUrl(QStringLiteral("https://live.evwsports.com/")));
}

void LivePortalView::clearCache() {
    if (m_profile) {
        m_profile->clearHttpCache();
        return;
    }
    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
        + QStringLiteral("/webcache");
    (void)QtConcurrent::run([cacheRoot]() {
        QDir(cacheRoot).removeRecursively();
    });
}

void LivePortalView::signOut() {
    ensureInitialized();
    if (!m_profile) return;
    m_hasPendingTile = false;
    m_logoutConfirmCount = 0;
    m_catalog.loggedIn = false;
    m_lastCatalogSignature = effectiveCatalogSignature(m_catalog);
    m_catalogWidget->setCatalog(m_catalog);
    publishAuthState();
    m_profile->cookieStore()->deleteAllCookies();
    m_profile->clearHttpCache();
    setMode(Mode::Catalog);
    QPointer<LivePortalView> self(this);
    QTimer::singleShot(120, this, [self]() {
        if (self && self->m_webView) {
            self->m_webView->setUrl(QUrl(QStringLiteral("https://live.evwsports.com/")));
        }
    });
}

} // namespace evw
