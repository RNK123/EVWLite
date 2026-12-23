#pragma once

#include "data/UpdateChecker.h"

#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QString>

#include <atomic>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

namespace evw {

class AppUpdater : public QObject {
    Q_OBJECT
public:
    enum class State {
        Idle,
        Checking,
        UpToDate,
        UpdateAvailable,
        Downloading,
        Verifying,
        Installing,
        Error
    };
    Q_ENUM(State)

    explicit AppUpdater(QObject* parent = nullptr);
    ~AppUpdater() override;

    State state() const { return m_state; }
    InstallKind installKind() const { return m_installKind; }
    QString currentVersion() const;
    const ReleaseInfo& latestRelease() const { return m_release; }
    const std::optional<ReleaseAsset>& selectedAsset() const { return m_selectedAsset; }
    QString statusMessage() const { return m_statusMessage; }
    int progressPercent() const { return m_progressPercent; }
    bool lastCheckUserInitiated() const { return m_userInitiated; }

    static bool autoCheckEnabled();
    static void setAutoCheckEnabled(bool enabled);

public slots:
    void checkForUpdates(bool userInitiated = false);
    void downloadAndInstall();
    void cancel();

signals:
    void stateChanged(evw::AppUpdater::State state);
    void progressChanged(int percent, qint64 received, qint64 total);
    void updateAvailable(const QString& version, const QString& notes, const QString& htmlUrl);
    void statusChanged(const QString& message);

private:
    static InstallKind detectInstallKind();
    static bool hasPacmanAndPkexec();

    void setState(State state, const QString& message = {});
    void startAssetDownload(const QString& expectedSha256);
    void finalizeDownload(const QString& expectedSha256);
    void installDownloadedFile(const QString& filePath);
    void installAppImage(const QString& filePath);
    void installPacmanPackage(const QString& filePath);
    void installStandaloneAppImage(const QString& filePath);
    static void relaunchAndQuit(const QString& executablePath, bool stripAppImageEnv);
    QString updatesCacheDir() const;

    QNetworkAccessManager* m_nam = nullptr;
    QPointer<QNetworkReply> m_activeReply;
    QPointer<QProcess> m_installProc;

    InstallKind m_installKind = InstallKind::Standalone;
    bool m_pacmanAvailable = false;
    State m_state = State::Idle;
    bool m_userInitiated = false;
    int m_progressPercent = 0;
    QString m_statusMessage;

    ReleaseInfo m_release;
    std::optional<ReleaseAsset> m_selectedAsset;
    std::optional<ReleaseAsset> m_shaAsset;
    QByteArray m_latestReleaseEtag;
    QByteArray m_latestReleaseLastModified;

    std::unique_ptr<QFile> m_downloadFile;
    std::unique_ptr<QCryptographicHash> m_hasher;
    std::shared_ptr<std::atomic_bool> m_cancelToken;
    QString m_downloadPartPath;
    QString m_downloadFinalPath;
};

} // namespace evw
