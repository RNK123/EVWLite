#pragma once

#include <QByteArray>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

#include <optional>

namespace evw {

inline constexpr const char* kGitHubRepo = "RNK123/EVWLite";
inline constexpr const char* kLatestReleaseApiUrl =
    "https://api.github.com/repos/RNK123/EVWLite/releases/latest";

enum class InstallKind {
    AppImage,
    PacmanPackage,
    Standalone
};

struct ReleaseAsset {
    QString name;
    QString downloadUrl;
    qint64 size = 0;
};

struct ReleaseInfo {
    QString tagName;
    QString version;
    QString releaseNotes;
    QString htmlUrl;
    bool prerelease = false;
    bool draft = false;
    QVector<ReleaseAsset> assets;

    bool valid() const {
        return !version.isEmpty() && !draft && !prerelease;
    }
};

struct ParsedVersion {
    int major = 0;
    int minor = 0;
    int patch = 0;
    QString prerelease;
    bool valid = false;
};

inline QString normalizeVersion(const QString& raw) {
    QString s = raw.trimmed();
    if (s.startsWith(QLatin1Char('v')) || s.startsWith(QLatin1Char('V'))) {
        s.remove(0, 1);
    }
    const int plusIdx = s.indexOf(QLatin1Char('+'));
    if (plusIdx >= 0) {
        s.truncate(plusIdx);
    }
    return s.trimmed();
}

inline ParsedVersion parseSemVer(const QString& raw) {
    ParsedVersion out;
    const QString norm = normalizeVersion(raw);
    if (norm.isEmpty()) return out;

    const int dashIdx = norm.indexOf(QLatin1Char('-'));
    const QString core = dashIdx >= 0 ? norm.left(dashIdx) : norm;
    if (dashIdx >= 0) {
        out.prerelease = norm.mid(dashIdx + 1).trimmed();
    }

    const QStringList parts = core.split(QLatin1Char('.'), Qt::KeepEmptyParts);
    if (parts.isEmpty() || parts.size() > 3) return out;

    bool okMaj = false;
    out.major = parts[0].toInt(&okMaj);
    if (!okMaj || out.major < 0) return out;

    if (parts.size() >= 2) {
        bool okMin = false;
        out.minor = parts[1].toInt(&okMin);
        if (!okMin || out.minor < 0) return out;
    }
    if (parts.size() >= 3) {
        bool okPatch = false;
        out.patch = parts[2].toInt(&okPatch);
        if (!okPatch || out.patch < 0) return out;
    }

    out.valid = true;
    return out;
}

inline int compareVersions(const QString& a, const QString& b) {
    const ParsedVersion va = parseSemVer(a);
    const ParsedVersion vb = parseSemVer(b);
    if (!va.valid || !vb.valid) {
        const QString na = normalizeVersion(a);
        const QString nb = normalizeVersion(b);
        return na < nb ? -1 : (na > nb ? 1 : 0);
    }
    if (va.major != vb.major) return va.major < vb.major ? -1 : 1;
    if (va.minor != vb.minor) return va.minor < vb.minor ? -1 : 1;
    if (va.patch != vb.patch) return va.patch < vb.patch ? -1 : 1;

    // Stable release (empty prerelease) is newer than any prerelease of same core version.
    if (va.prerelease.isEmpty() && vb.prerelease.isEmpty()) return 0;
    if (va.prerelease.isEmpty()) return 1;
    if (vb.prerelease.isEmpty()) return -1;

    const QStringList pa = va.prerelease.split(QLatin1Char('.'));
    const QStringList pb = vb.prerelease.split(QLatin1Char('.'));
    const int n = std::min(pa.size(), pb.size());
    for (int i = 0; i < n; ++i) {
        if (pa[i] == pb[i]) continue;
        bool numA = false, numB = false;
        const int ia = pa[i].toInt(&numA);
        const int ib = pb[i].toInt(&numB);
        if (numA && numB) return ia < ib ? -1 : 1;
        if (numA != numB) return numA ? -1 : 1;
        return pa[i] < pb[i] ? -1 : 1;
    }
    if (pa.size() != pb.size()) return pa.size() < pb.size() ? -1 : 1;
    return 0;
}

inline bool isNewerVersion(const QString& candidate, const QString& current) {
    const ParsedVersion vc = parseSemVer(candidate);
    const ParsedVersion vcur = parseSemVer(current);
    if (!vc.valid || !vcur.valid) return false;
    return compareVersions(candidate, current) > 0;
}

inline bool isTrustedReleaseUrl(const QUrl& url) {
    if (!url.isValid() || url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString host = url.host().toLower();
    return host == QLatin1String("github.com")
        || host == QLatin1String("api.github.com")
        || host == QLatin1String("objects.githubusercontent.com")
        || host == QLatin1String("release-assets.githubusercontent.com")
        || host.endsWith(QLatin1String(".githubusercontent.com"));
}

inline bool isSafeReleaseAssetName(const QString& name) {
    if (name.isEmpty() || name == QLatin1String(".")) return false;
    if (name.contains(QLatin1Char('/'))
        || name.contains(QLatin1Char('\\'))
        || name.contains(QStringLiteral(".."))
        || name.contains(QLatin1Char('\0'))) {
        return false;
    }
    return QFileInfo(name).fileName() == name;
}

inline ReleaseInfo parseGitHubReleaseJson(const QByteArray& json) {
    ReleaseInfo info;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return info;
    }
    const QJsonObject obj = doc.object();
    info.tagName = obj.value(QStringLiteral("tag_name")).toString().trimmed();
    info.version = normalizeVersion(info.tagName);
    info.releaseNotes = obj.value(QStringLiteral("body")).toString().trimmed();
    info.htmlUrl = obj.value(QStringLiteral("html_url")).toString().trimmed();
    info.prerelease = obj.value(QStringLiteral("prerelease")).toBool(false);
    info.draft = obj.value(QStringLiteral("draft")).toBool(false);

    const QJsonArray assets = obj.value(QStringLiteral("assets")).toArray();
    info.assets.reserve(assets.size());
    for (const QJsonValue& val : assets) {
        if (!val.isObject()) continue;
        const QJsonObject aObj = val.toObject();
        ReleaseAsset asset;
        asset.name = aObj.value(QStringLiteral("name")).toString().trimmed();
        asset.downloadUrl = aObj.value(QStringLiteral("browser_download_url")).toString().trimmed();
        asset.size = static_cast<qint64>(aObj.value(QStringLiteral("size")).toDouble(0));
        if (isSafeReleaseAssetName(asset.name) && isTrustedReleaseUrl(QUrl(asset.downloadUrl))) {
            info.assets.push_back(std::move(asset));
        }
    }
    return info;
}

inline QString parseSha256ForAsset(const QString& sha256SumsText, const QString& assetName) {
    if (assetName.isEmpty()) return {};
    const QStringList lines = sha256SumsText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        // Standard sha256sum format: "<64-hex>  <filename>" or "<64-hex> *<filename>"
        const int sep = line.indexOf(QLatin1Char(' '));
        if (sep != 64) continue;
        const QString hash = line.left(64).toLower();
        bool validHex = true;
        for (const QChar ch : hash) {
            const ushort u = ch.unicode();
            const bool isHex = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'f');
            if (!isHex) {
                validHex = false;
                break;
            }
        }
        if (!validHex) continue;
        QString filePart = line.mid(sep).trimmed();
        if (filePart.startsWith(QLatin1Char('*'))) {
            filePart.remove(0, 1);
        }
        if (filePart == assetName || filePart.endsWith(QLatin1Char('/') + assetName)) {
            return hash;
        }
    }
    return {};
}

inline std::optional<ReleaseAsset> findSha256SumsAsset(const ReleaseInfo& info) {
    for (const ReleaseAsset& a : info.assets) {
        if (a.name.compare(QStringLiteral("SHA256SUMS.txt"), Qt::CaseInsensitive) == 0) {
            return a;
        }
    }
    return std::nullopt;
}

inline std::optional<ReleaseAsset> selectDesktopAsset(const ReleaseInfo& info, InstallKind kind,
                                                      bool pacmanAvailable = false) {
    auto findEnding = [&](const QString& suffix) -> std::optional<ReleaseAsset> {
        for (const ReleaseAsset& a : info.assets) {
            if (a.name.endsWith(suffix, Qt::CaseInsensitive)) {
                return a;
            }
        }
        return std::nullopt;
    };

    if (kind == InstallKind::AppImage) {
        return findEnding(QStringLiteral(".AppImage"));
    }
    if (kind == InstallKind::PacmanPackage) {
        if (auto pkg = findEnding(QStringLiteral(".pkg.tar.zst"))) return pkg;
        if (auto pkg = findEnding(QStringLiteral(".pkg.tar.xz"))) return pkg;
        return std::nullopt;
    }
    // Standalone: prefer pacman package on Arch/CachyOS if pkexec/pacman is available, else AppImage.
    if (pacmanAvailable) {
        if (auto pkg = findEnding(QStringLiteral(".pkg.tar.zst"))) return pkg;
    }
    if (auto appImg = findEnding(QStringLiteral(".AppImage"))) return appImg;
    return findEnding(QStringLiteral(".pkg.tar.zst"));
}

} // namespace evw
