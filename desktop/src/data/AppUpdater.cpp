#include "data/AppUpdater.h"
#include "util/DiagnosticLogger.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

#include <cstdio>
#include <unistd.h>

namespace evw {

namespace {
constexpr const char* kAutoUpdateKey = "updates/autoCheck";

QNetworkRequest makeGitHubRequest(const QUrl& url, const QString& appVersion, bool apiJson) {
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(25000);
    req.setRawHeader("User-Agent",
                     QStringLiteral("EVWLite/%1 (Linux)").arg(appVersion).toUtf8());
    if (apiJson) {
        req.setRawHeader("Accept", "application/vnd.github+json");
        req.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    }
    return req;
}

bool copyFileWithOverwrite(const QString& src, const QString& dst) {
    QFile::remove(dst);
    return QFile::copy(src, dst);
}
} // namespace

AppUpdater::AppUpdater(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)),
      m_installKind(detectInstallKind()),
      m_pacmanAvailable(hasPacmanAndPkexec()) {}

AppUpdater::~AppUpdater() {
    cancel();
}

InstallKind AppUpdater::detectInstallKind() {
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    if (!appImage.isEmpty() && QFileInfo::exists(appImage)) {
        return InstallKind::AppImage;
    }
    const QString exePath = QCoreApplication::applicationFilePath();
    if (hasPacmanAndPkexec() && exePath.startsWith(QStringLiteral("/usr/"))) {
        return InstallKind::PacmanPackage;
    }
    return InstallKind::Standalone;
}

bool AppUpdater::hasPacmanAndPkexec() {
    return QFileInfo::exists(QStringLiteral("/usr/bin/pacman"))
        && QFileInfo::exists(QStringLiteral("/usr/bin/pkexec"));
}

QString AppUpdater::currentVersion() const {
    const QString v = normalizeVersion(QCoreApplication::applicationVersion());
    return v.isEmpty() ? QStringLiteral("1.0.0") : v;
}

bool AppUpdater::autoCheckEnabled() {
    return QSettings().value(QLatin1String(kAutoUpdateKey), true).toBool();
}

void AppUpdater::setAutoCheckEnabled(bool enabled) {
    QSettings().setValue(QLatin1String(kAutoUpdateKey), enabled);
}

QString AppUpdater::updatesCacheDir() const {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    const QString dir = QDir(base).filePath(QStringLiteral("updates"));
    QDir().mkpath(dir);
    return dir;
}

void AppUpdater::setState(State state, const QString& message) {
    m_state = state;
    m_statusMessage = message;
    emit stateChanged(state);
    emit statusChanged(message);
}

void AppUpdater::cancel() {
    if (m_cancelToken) {
        m_cancelToken->store(true, std::memory_order_release);
        m_cancelToken.reset();
    }
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
    if (m_downloadFile) {
        m_downloadFile->close();
        m_downloadFile.reset();
    }
    m_hasher.reset();
    if (!m_downloadPartPath.isEmpty()) {
        QFile::remove(m_downloadPartPath);
        m_downloadPartPath.clear();
    }
    if (m_installProc && m_installProc->state() != QProcess::NotRunning) {
        m_installProc->terminate();
    }
    m_progressPercent = 0;
    if (m_release.valid() && isNewerVersion(m_release.version, currentVersion())) {
        setState(State::UpdateAvailable,
                 QStringLiteral("Version v%1 disponible").arg(m_release.version));
    } else if (m_state != State::Idle) {
        setState(State::Idle, QString());
    }
}

void AppUpdater::checkForUpdates(bool userInitiated) {
    if (m_state == State::Checking || m_state == State::Downloading
        || m_state == State::Verifying || m_state == State::Installing) {
        return;
    }
    m_userInitiated = userInitiated;
    setState(State::Checking, QStringLiteral("Vérification des mises à jour…"));

    QNetworkRequest req = makeGitHubRequest(
        QUrl(QLatin1String(kLatestReleaseApiUrl)), currentVersion(), true);
    if (!m_latestReleaseEtag.isEmpty()) {
        req.setRawHeader("If-None-Match", m_latestReleaseEtag);
    }
    if (!m_latestReleaseLastModified.isEmpty()) {
        req.setRawHeader("If-Modified-Since", m_latestReleaseLastModified);
    }
    QNetworkReply* reply = m_nam->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_activeReply == reply) m_activeReply = nullptr;
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray respEtag = reply->rawHeader("ETag").trimmed();
        const QByteArray respLastMod = reply->rawHeader("Last-Modified").trimmed();
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray body = (netErr == QNetworkReply::NoError && httpStatus != 304) ? reply->readAll() : QByteArray();
        reply->deleteLater();

        if (m_state != State::Checking) {
            return;
        }
        if (httpStatus == 304) {
            if (!respEtag.isEmpty()) m_latestReleaseEtag = respEtag;
            if (!respLastMod.isEmpty()) m_latestReleaseLastModified = respLastMod;
            if (m_release.valid() && isNewerVersion(m_release.version, currentVersion())) {
                setState(State::UpdateAvailable,
                         QStringLiteral("Version v%1 disponible").arg(m_release.version));
                emit updateAvailable(m_release.version, m_release.releaseNotes, m_release.htmlUrl);
            } else {
                setState(State::UpToDate,
                         QStringLiteral("EVWLite v%1 est à jour").arg(currentVersion()));
            }
            return;
        }
        if (netErr != QNetworkReply::NoError) {
            if (httpStatus == 404) {
                setState(State::UpToDate,
                         QStringLiteral("À jour (v%1)").arg(currentVersion()));
                return;
            }
            if (m_userInitiated) {
                setState(State::Error,
                         QStringLiteral("Impossible de vérifier les mises à jour (%1).")
                             .arg(errStr));
            } else {
                setState(State::Idle, QString());
            }
            return;
        }

        const ReleaseInfo info = parseGitHubReleaseJson(body);
        if (!info.valid()) {
            if (m_userInitiated) {
                setState(State::Error, QStringLiteral("Réponse GitHub Releases invalide."));
            } else {
                setState(State::Idle, QString());
            }
            return;
        }

        if (!respEtag.isEmpty()) m_latestReleaseEtag = respEtag;
        if (!respLastMod.isEmpty()) m_latestReleaseLastModified = respLastMod;
        m_release = info;
        m_shaAsset = findSha256SumsAsset(info);
        m_selectedAsset = selectDesktopAsset(info, m_installKind, m_pacmanAvailable);

        if (isNewerVersion(info.version, currentVersion())) {
            setState(State::UpdateAvailable,
                     QStringLiteral("Version v%1 disponible").arg(info.version));
            emit updateAvailable(info.version, info.releaseNotes, info.htmlUrl);
        } else {
            setState(State::UpToDate,
                     QStringLiteral("EVWLite v%1 est à jour").arg(currentVersion()));
        }
    });
}

void AppUpdater::downloadAndInstall() {
    if (!m_release.valid() || !m_selectedAsset.has_value()) {
        setState(State::Error, QStringLiteral("Aucun paquet compatible trouvé pour cette release."));
        return;
    }
    if (m_state == State::Downloading || m_state == State::Verifying || m_state == State::Installing) {
        return;
    }

    m_progressPercent = 0;
    if (!m_shaAsset.has_value() || !isTrustedReleaseUrl(QUrl(m_shaAsset->downloadUrl))) {
        setState(State::Error,
                 QStringLiteral("Empreintes SHA-256 manquantes ou non fiables pour cette release."));
        return;
    }

    setState(State::Downloading, QStringLiteral("Récupération des empreintes SHA-256…"));
    const QNetworkRequest req = makeGitHubRequest(
        QUrl(m_shaAsset->downloadUrl), currentVersion(), false);
    QNetworkReply* reply = m_nam->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_activeReply == reply) m_activeReply = nullptr;
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setState(State::Error,
                     QStringLiteral("Échec du téléchargement de SHA256SUMS.txt (%1).")
                         .arg(reply->errorString()));
            return;
        }
        const QString sumsText = QString::fromUtf8(reply->readAll());
        const QString expected = parseSha256ForAsset(sumsText, m_selectedAsset->name);
        if (expected.isEmpty()) {
            setState(State::Error,
                     QStringLiteral("Empreinte SHA-256 introuvable pour %1.")
                         .arg(m_selectedAsset->name));
            return;
        }
        startAssetDownload(expected);
    });
}

void AppUpdater::startAssetDownload(const QString& expectedSha256) {
    const ReleaseAsset& asset = *m_selectedAsset;
    if (!isSafeReleaseAssetName(asset.name)) {
        setState(State::Error, QStringLiteral("Nom de fichier de mise à jour invalide."));
        return;
    }
    const QUrl url(asset.downloadUrl);
    if (!isTrustedReleaseUrl(url)) {
        setState(State::Error, QStringLiteral("URL de téléchargement non autorisée."));
        return;
    }

    const QString cacheDir = updatesCacheDir();
    // Clean older downloaded packages to keep cache lean.
    const QFileInfoList stale = QDir(cacheDir).entryInfoList(QDir::Files);
    for (const QFileInfo& fi : stale) {
        QFile::remove(fi.absoluteFilePath());
    }

    m_downloadFinalPath = QDir(cacheDir).filePath(asset.name);
    m_downloadPartPath = m_downloadFinalPath + QStringLiteral(".part");

    m_downloadFile = std::make_unique<QFile>(m_downloadPartPath);
    if (!m_downloadFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_downloadFile.reset();
        setState(State::Error, QStringLiteral("Impossible de créer le fichier temporaire."));
        return;
    }
    m_hasher = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);

    setState(State::Downloading,
             QStringLiteral("Téléchargement de %1…").arg(asset.name));

    QNetworkRequest req = makeGitHubRequest(url, currentVersion(), false);
    req.setTransferTimeout(180000);
    QNetworkReply* reply = m_nam->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (!m_downloadFile || !m_hasher) return;
        const QByteArray chunk = reply->readAll();
        if (!chunk.isEmpty()) {
            const qint64 written = m_downloadFile->write(chunk);
            if (written != chunk.size()) {
                if (m_activeReply == reply) m_activeReply = nullptr;
                reply->disconnect(this);
                reply->abort();
                reply->deleteLater();
                m_downloadFile->close();
                m_downloadFile.reset();
                m_hasher.reset();
                QFile::remove(m_downloadPartPath);
                m_downloadPartPath.clear();
                setState(State::Error, QStringLiteral("Erreur d'écriture disque pendant le téléchargement."));
                return;
            }
            m_hasher->addData(chunk);
        }
    });

    connect(reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
                if (m_state != State::Downloading && m_state != State::Verifying) {
                    return;
                }
                const qint64 effectiveTotal = total > 0 ? total
                    : (m_selectedAsset ? m_selectedAsset->size : 0);
                int pct = 0;
                if (effectiveTotal > 0) {
                    pct = static_cast<int>(std::clamp<qint64>((received * 100) / effectiveTotal, 0, 100));
                }
                m_progressPercent = pct;
                emit progressChanged(pct, received, effectiveTotal);
            });

    connect(reply, &QNetworkReply::finished, this, [this, reply, expectedSha256]() {
        if (m_activeReply == reply) m_activeReply = nullptr;
        if (m_state != State::Downloading && m_state != State::Verifying) {
            reply->deleteLater();
            return;
        }
        bool writeError = false;
        if (m_downloadFile && m_hasher) {
            const QByteArray rem = reply->readAll();
            if (!rem.isEmpty()) {
                const qint64 written = m_downloadFile->write(rem);
                if (written != rem.size()) {
                    writeError = true;
                } else {
                    m_hasher->addData(rem);
                }
            }
        }
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        reply->deleteLater();

        if (writeError) {
            if (m_downloadFile) {
                m_downloadFile->close();
                m_downloadFile.reset();
            }
            m_hasher.reset();
            QFile::remove(m_downloadPartPath);
            m_downloadPartPath.clear();
            setState(State::Error, QStringLiteral("Erreur d'écriture disque pendant le téléchargement."));
            return;
        }

        if (netErr != QNetworkReply::NoError) {
            if (m_downloadFile) {
                m_downloadFile->close();
                m_downloadFile.reset();
            }
            m_hasher.reset();
            QFile::remove(m_downloadPartPath);
            if (netErr != QNetworkReply::OperationCanceledError) {
                setState(State::Error,
                         QStringLiteral("Erreur de téléchargement (%1).").arg(errStr));
            }
            return;
        }
        finalizeDownload(expectedSha256);
    });
}

void AppUpdater::finalizeDownload(const QString& expectedSha256) {
    setState(State::Verifying, QStringLiteral("Vérification de l'intégrité SHA-256…"));

    if (!m_downloadFile || !m_hasher) {
        setState(State::Error, QStringLiteral("État de téléchargement invalide."));
        return;
    }

    const bool flushOk = m_downloadFile->flush();
    m_downloadFile->close();
    m_downloadFile.reset();

    const QString actualSha = QString::fromLatin1(m_hasher->result().toHex()).toLower();
    m_hasher.reset();

    if (!flushOk) {
        QFile::remove(m_downloadPartPath);
        setState(State::Error, QStringLiteral("Erreur d'écriture disque."));
        return;
    }

    if (expectedSha256.isEmpty() || actualSha != expectedSha256.toLower()) {
        DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("updater"),
                                 QStringLiteral("SHA-256 verification failed: expected=%1 actual=%2")
                                     .arg(expectedSha256, actualSha));
        QFile::remove(m_downloadPartPath);
        setState(State::Error,
                 QStringLiteral("Échec de vérification SHA-256 : fichier corrompu."));
        return;
    }

    QFile::remove(m_downloadFinalPath);
    if (!QFile::rename(m_downloadPartPath, m_downloadFinalPath)) {
        QFile::remove(m_downloadPartPath);
        setState(State::Error, QStringLiteral("Impossible de finaliser le fichier téléchargé."));
        return;
    }
    m_downloadPartPath.clear();

    installDownloadedFile(m_downloadFinalPath);
}

void AppUpdater::installDownloadedFile(const QString& filePath) {
    if (m_installKind == InstallKind::AppImage) {
        installAppImage(filePath);
    } else if (filePath.endsWith(QStringLiteral(".pkg.tar.zst"), Qt::CaseInsensitive)
               || filePath.endsWith(QStringLiteral(".pkg.tar.xz"), Qt::CaseInsensitive)) {
        installPacmanPackage(filePath);
    } else if (filePath.endsWith(QStringLiteral(".AppImage"), Qt::CaseInsensitive)) {
        installStandaloneAppImage(filePath);
    } else {
        setState(State::Error,
                 QStringLiteral("Format de paquet non pris en charge : %1")
                     .arg(QFileInfo(filePath).fileName()));
    }
}

void AppUpdater::installAppImage(const QString& downloadedPath) {
    const QString targetPath = qEnvironmentVariable("APPIMAGE");
    if (targetPath.isEmpty()) {
        installStandaloneAppImage(downloadedPath);
        return;
    }
    if (!isSafeReleaseAssetName(m_release.version)) {
        setState(State::Error, QStringLiteral("Numéro de version invalide pour le fichier temporaire."));
        return;
    }
    setState(State::Installing, QStringLiteral("Application de la mise à jour AppImage…"));

    const QFileInfo targetInfo(targetPath);
    const QString targetDir = targetInfo.absolutePath();
    const QString stagedPath = QDir(targetDir)
        .filePath(QStringLiteral(".evwlite-update-%1.AppImage").arg(m_release.version));

    auto cancelToken = std::make_shared<std::atomic_bool>(false);
    m_cancelToken = cancelToken;
    QPointer<AppUpdater> self(this);
    QObject* guiReceiver = QCoreApplication::instance();
    (void)QtConcurrent::run([self, guiReceiver, cancelToken, downloadedPath, stagedPath, targetPath, targetDir]() {
        if (cancelToken->load(std::memory_order_acquire)) {
            return;
        }
        const bool copyOk = copyFileWithOverwrite(downloadedPath, stagedPath);
        if (copyOk) {
            QFile::setPermissions(stagedPath,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                                      | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                      | QFileDevice::ReadOther | QFileDevice::ExeOther);
        }
        if (cancelToken->load(std::memory_order_acquire)) {
            if (copyOk) QFile::remove(stagedPath);
            return;
        }
        if (!guiReceiver) {
            if (copyOk) QFile::remove(stagedPath);
            return;
        }
        QMetaObject::invokeMethod(guiReceiver, [self, cancelToken, copyOk, downloadedPath, stagedPath, targetPath, targetDir]() {
            if (!self || cancelToken->load(std::memory_order_acquire)) {
                if (copyOk) QFile::remove(stagedPath);
                return;
            }
            if (self->m_cancelToken == cancelToken) {
                self->m_cancelToken.reset();
            }
            if (!copyOk) {
                self->setState(State::Error,
                               QStringLiteral("Impossible d'écrire dans %1 (vérifie les permissions).")
                                   .arg(targetDir));
                return;
            }
            const QByteArray srcBytes = QFile::encodeName(stagedPath);
            const QByteArray dstBytes = QFile::encodeName(targetPath);
            if (::rename(srcBytes.constData(), dstBytes.constData()) != 0) {
                QFile::remove(stagedPath);
                self->setState(State::Error,
                               QStringLiteral("Impossible de remplacer l'AppImage %1.").arg(targetPath));
                return;
            }
            QFile::remove(downloadedPath);
            self->relaunchAndQuit(targetPath, true);
        }, Qt::QueuedConnection);
    });
}

void AppUpdater::installPacmanPackage(const QString& pkgPath) {
    if (!m_pacmanAvailable) {
        setState(State::Error,
                 QStringLiteral("pkexec/pacman introuvable. Paquet téléchargé : %1").arg(pkgPath));
        return;
    }
    setState(State::Installing,
             QStringLiteral("Installation du paquet CachyOS (authentification requise)…"));

    auto* proc = new QProcess(this);
    m_installProc = proc;
    proc->setProcessChannelMode(QProcess::MergedChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, pkgPath](int exitCode, QProcess::ExitStatus exitStatus) {
                const QString output = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
                if (m_installProc == proc) m_installProc = nullptr;
                proc->deleteLater();

                if (exitStatus == QProcess::NormalExit && exitCode == 0) {
                    QFile::remove(pkgPath);
                    relaunchAndQuit(QCoreApplication::applicationFilePath(), false);
                    return;
                }
                if (exitCode == 126 || exitCode == 127) {
                    // User dismissed Polkit dialog
                    setState(State::UpdateAvailable,
                             QStringLiteral("Installation annulée — v%1 disponible")
                                 .arg(m_release.version));
                    return;
                }
                DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("updater"),
                                         QStringLiteral("pacman -U failed (%1): %2")
                                             .arg(exitCode)
                                             .arg(output.left(300)));
                setState(State::Error,
                         QStringLiteral("Échec de l'installation pacman (code %1).").arg(exitCode));
            });

    proc->start(QStringLiteral("/usr/bin/pkexec"),
                {QStringLiteral("/usr/bin/pacman"), QStringLiteral("-U"),
                 QStringLiteral("--noconfirm"), pkgPath});
}

void AppUpdater::installStandaloneAppImage(const QString& downloadedPath) {
    setState(State::Installing, QStringLiteral("Préparation de la nouvelle AppImage…"));
    QString destDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (destDir.isEmpty()) destDir = QDir::homePath();
    QDir().mkpath(destDir);
    const QString destPath = QDir(destDir).filePath(QFileInfo(downloadedPath).fileName());
    QPointer<AppUpdater> self(this);
    (void)QtConcurrent::run([self, downloadedPath, destPath, destDir]() {
        const bool copyOk = copyFileWithOverwrite(downloadedPath, destPath);
        if (copyOk) {
            QFile::setPermissions(destPath,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                                      | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                      | QFileDevice::ReadOther | QFileDevice::ExeOther);
        }
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, copyOk, downloadedPath, destPath, destDir]() {
            if (!self) return;
            if (!copyOk) {
                self->setState(State::Error,
                               QStringLiteral("Impossible de copier l'AppImage vers %1.").arg(destDir));
                return;
            }
            QFile::remove(downloadedPath);
            self->relaunchAndQuit(destPath, true);
        }, Qt::QueuedConnection);
    });
}

void AppUpdater::relaunchAndQuit(const QString& executablePath, bool stripAppImageEnv) {
    QProcess proc;
    proc.setProgram(executablePath);
    if (stripAppImageEnv) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.remove(QStringLiteral("APPIMAGE"));
        env.remove(QStringLiteral("APPDIR"));
        env.remove(QStringLiteral("ARGV0"));
        env.remove(QStringLiteral("OWD"));
        env.remove(QStringLiteral("LD_LIBRARY_PATH"));
        env.remove(QStringLiteral("QT_PLUGIN_PATH"));
        env.remove(QStringLiteral("QML2_IMPORT_PATH"));
        env.remove(QStringLiteral("QTWEBENGINEPROCESS_PATH"));
        env.remove(QStringLiteral("QTWEBENGINE_RESOURCES_PATH"));
        env.remove(QStringLiteral("QTWEBENGINE_LOCALES_PATH"));
        proc.setProcessEnvironment(env);
    }
    if (proc.startDetached()) {
        QCoreApplication::quit();
    }
}

} // namespace evw
