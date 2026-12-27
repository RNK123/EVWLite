#include "web/EvwWebProfile.h"
#include "util/DiagnosticLogger.h"
#include "web/TrackerFilter.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEnginePermission>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <memory>

namespace evw {

namespace {

QString scanWidevineLibrary() {
    const QByteArray envPath = qgetenv("EVWLITE_WIDEVINE_PATH");
    if (!envPath.isEmpty() && QFileInfo::exists(QString::fromLocal8Bit(envPath))) {
        return QString::fromLocal8Bit(envPath);
    }

    const QString home = QDir::homePath();
    const QStringList baseDirs = {
        home + QStringLiteral("/.config/BraveSoftware/Brave-Browser/WidevineCdm"),
        home + QStringLiteral("/.config/Codex/WidevineCdm"),
        home + QStringLiteral("/.config/chromium/WidevineCdm"),
        home + QStringLiteral("/.config/google-chrome/WidevineCdm"),
    };

    for (const QString& base : baseDirs) {
        QFile ptr(base + QStringLiteral("/latest-component-updated-widevine-cdm"));
        if (ptr.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(ptr.readAll());
            if (doc.isObject()) {
                const QString p = doc.object().value(QStringLiteral("Path")).toString();
                if (!p.isEmpty()) {
                    const QString lib = p + QStringLiteral("/_platform_specific/linux_x64/libwidevinecdm.so");
                    if (QFileInfo::exists(lib)) return lib;
                }
            }
        }
        QDir dir(base);
        if (dir.exists()) {
            const QStringList subs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
            for (const QString& sub : subs) {
                const QString lib = base + QLatin1Char('/') + sub + QStringLiteral("/_platform_specific/linux_x64/libwidevinecdm.so");
                if (QFileInfo::exists(lib)) return lib;
            }
        }
    }

    const QStringList systemCandidates = {
        QStringLiteral("/usr/lib/chromium/WidevineCdm/_platform_specific/linux_x64/libwidevinecdm.so"),
        QStringLiteral("/usr/lib/chromium-dev/WidevineCdm/_platform_specific/linux_x64/libwidevinecdm.so"),
        QStringLiteral("/opt/google/chrome/WidevineCdm/_platform_specific/linux_x64/libwidevinecdm.so"),
        QStringLiteral("/usr/lib/qt6/plugins/ppapi/libwidevinecdm.so"),
    };
    for (const QString& p : systemCandidates) {
        if (QFileInfo::exists(p)) return p;
    }
    return {};
}

// Scans the filesystem once; the result is stable for the process lifetime.
QString findWidevineLibrary() {
    static const QString cached = scanWidevineLibrary();
    return cached;
}
} // namespace

TrackerBlocker::TrackerBlocker(QObject* parent)
    : QWebEngineUrlRequestInterceptor(parent) {}

void TrackerBlocker::interceptRequest(QWebEngineUrlRequestInfo& info) {
    if (shouldBlockTrackerHost(info.requestUrl().host())) {
        info.block(true);
    }
}

void configureChromiumFlags() {
    QStringList flags;
    const QByteArray existing = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    const QStringList requiredFeatures = {
        QStringLiteral("VaapiVideoDecoder"),
        QStringLiteral("VaapiVideoDecodeLinuxGL"),
        QStringLiteral("CanvasOopRasterization"),
    };
    bool mergedEnableFeatures = false;
    if (!existing.isEmpty()) {
        const QStringList existingTokens = QString::fromLocal8Bit(existing)
            .split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const QString& tok : existingTokens) {
            if (tok.startsWith(QLatin1String("--enable-features="))) {
                QStringList feats = tok.mid(18).split(QLatin1Char(','), Qt::SkipEmptyParts);
                for (const QString& reqFeat : requiredFeatures) {
                    if (!feats.contains(reqFeat)) {
                        feats.append(reqFeat);
                    }
                }
                flags.append(QStringLiteral("--enable-features=%1").arg(feats.join(QLatin1Char(','))));
                mergedEnableFeatures = true;
            } else {
                flags.append(tok);
            }
        }
    }
    flags << QStringLiteral("--enable-gpu-rasterization")
          << QStringLiteral("--ignore-gpu-blocklist")
          << QStringLiteral("--disable-background-timer-throttling");
    if (!mergedEnableFeatures) {
        flags << QStringLiteral("--enable-features=%1").arg(requiredFeatures.join(QLatin1Char(',')));
    }
    flags << QStringLiteral("--enable-zero-copy")
          << QStringLiteral("--enable-accelerated-video-decode")
          << QStringLiteral("--enable-native-gpu-memory-buffers")
          << QStringLiteral("--enable-smooth-scrolling");

    const QString widevinePath = findWidevineLibrary();
    if (!widevinePath.isEmpty()) {
        flags << QStringLiteral("--widevine-path=%1").arg(widevinePath);
    }

    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.join(QLatin1Char(' ')).toLocal8Bit());
}

QWebEngineProfile* createEvwWebProfile(QObject* parent) {
    auto* profile = new QWebEngineProfile(QStringLiteral("evw-lite-session"), parent);
    const QString dataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/webprofile");
    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/webcache");
    QDir().mkpath(dataRoot);
    QDir().mkpath(cacheRoot);

    profile->setPersistentStoragePath(dataRoot);
    profile->setCachePath(cacheRoot);
    profile->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);
    profile->setPersistentPermissionsPolicy(QWebEngineProfile::PersistentPermissionsPolicy::StoreOnDisk);
    profile->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
    profile->setHttpCacheMaximumSize(256 * 1024 * 1024);

    auto* settings = profile->settings();
    settings->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    settings->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
    settings->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
    settings->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, true);
    settings->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, true);
    settings->setAttribute(QWebEngineSettings::AllowWindowActivationFromJavaScript, true);
    settings->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, true);
    settings->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled, true);
    settings->setAttribute(QWebEngineSettings::PluginsEnabled, false);
    settings->setAttribute(QWebEngineSettings::PdfViewerEnabled, false);

    profile->setUrlRequestInterceptor(new TrackerBlocker(profile));
    return profile;
}

EvwWebPage::EvwWebPage(QWebEngineProfile* profile, QObject* parent)
    : QWebEnginePage(profile, parent) {
    connect(this, &QWebEnginePage::permissionRequested, this, [](const QWebEnginePermission& perm) {
        if (isTrustedMediaPermissionHost(perm.origin().host())) {
            perm.grant();
        } else {
            perm.deny();
        }
    });
}

void EvwWebPage::javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level,
                                          const QString& message,
                                          int lineNumber,
                                          const QString& sourceID) {
    if (level == QWebEnginePage::ErrorMessageLevel) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        const QString formatted = QStringLiteral("%1:%2 %3").arg(sourceID).arg(lineNumber).arg(message);
        const bool isConsecutiveDup = (formatted == m_lastConsoleMsg && (nowMs - m_lastConsoleMsgMs) < 5000);
        if (nowMs - m_consoleWindowStartMs >= 1000) {
            m_consoleWindowStartMs = nowMs;
            m_consoleCountInWindow = 0;
        }
        if (!isConsecutiveDup && m_consoleCountInWindow < 5) {
            m_lastConsoleMsg = formatted;
            m_lastConsoleMsgMs = nowMs;
            ++m_consoleCountInWindow;
            evw::DiagnosticLogger::record(
                QStringLiteral("ERROR"),
                QStringLiteral("webengine-js"),
                formatted);
        }
    }
    QWebEnginePage::javaScriptConsoleMessage(level, message, lineNumber, sourceID);
}

QWebEnginePage* EvwWebPage::createWindow(WebWindowType) {
    QPointer<QWidget> parentWin(QApplication::activeWindow());
    auto* dlg = new QDialog(parentWin, Qt::Window);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(QStringLiteral("Connexion sécurisée"));
    dlg->resize(520, 680);
    auto* lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(0, 0, 0, 0);

    auto* view = new QWebEngineView(dlg);
    auto* page = new EvwWebPage(profile(), view);
    view->setPage(page);
    lay->addWidget(view);

    connect(page, &QWebEnginePage::windowCloseRequested, dlg, &QDialog::close);
    connect(this, &QObject::destroyed, dlg, &QDialog::close);
    QPointer<EvwWebPage> self(this);
    auto handledGoogle = std::make_shared<bool>(false);
    connect(page, &QWebEnginePage::urlChanged, dlg, [self, dlg, handledGoogle](const QUrl& u) {
        if (!self) {
            dlg->close();
            return;
        }
        if (*handledGoogle) return;
        if (isGoogleOAuthHost(u.host())) {
            *handledGoogle = true;
            const QString targetUrl = self->url().isValid() ? self->url().toString() : QStringLiteral("https://live.evwsports.com/");
            dlg->close();
            emit self->googleOAuthBlocked(targetUrl);
        }
    });
    connect(dlg, &QObject::destroyed, this, [parentWin]() {
        if (parentWin) {
            parentWin->raise();
            parentWin->activateWindow();
        }
    });
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    view->setFocus();
    return page;
}

void openInDedicatedBrowser(const QString& url) {
    const QString target = url.isEmpty() ? QStringLiteral("https://live.evwsports.com/") : url;
    for (const char* bin : {"brave", "brave-browser", "chromium", "google-chrome-stable"}) {
        const QString exe = QStandardPaths::findExecutable(QLatin1String(bin));
        if (!exe.isEmpty()) {
            if (QProcess::startDetached(exe, {QStringLiteral("--app=%1").arg(target)})) {
                return;
            }
        }
    }
    QDesktopServices::openUrl(QUrl(target));
}

} // namespace evw
