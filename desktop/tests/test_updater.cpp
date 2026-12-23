#include "data/UpdateChecker.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            std::exit(1);                                                                \
        }                                                                                \
    } while (0)

int main() {
    // 1. SemVer normalization and comparison
    CHECK(evw::normalizeVersion(QStringLiteral("v1.2.3")) == QStringLiteral("1.2.3"));
    CHECK(evw::normalizeVersion(QStringLiteral(" V2.0.1+build42 ")) == QStringLiteral("2.0.1"));
    CHECK(evw::compareVersions(QStringLiteral("1.0.1"), QStringLiteral("1.0.0")) > 0);
    CHECK(evw::compareVersions(QStringLiteral("1.2.0"), QStringLiteral("1.1.9")) > 0);
    CHECK(evw::compareVersions(QStringLiteral("2.0.0"), QStringLiteral("1.9.9")) > 0);
    CHECK(evw::compareVersions(QStringLiteral("1.0.0"), QStringLiteral("v1.0.0")) == 0);
    CHECK(evw::compareVersions(QStringLiteral("1.0.0"), QStringLiteral("1.0.0-beta.1")) > 0);
    CHECK(evw::compareVersions(QStringLiteral("1.0.0-beta.2"), QStringLiteral("1.0.0-beta.1")) > 0);
    CHECK(evw::isNewerVersion(QStringLiteral("v1.1.0"), QStringLiteral("1.0.0")));
    CHECK(!evw::isNewerVersion(QStringLiteral("v1.0.0"), QStringLiteral("1.0.0")));
    CHECK(!evw::isNewerVersion(QStringLiteral("v0.9.9"), QStringLiteral("1.0.0")));
    CHECK(!evw::isNewerVersion(QStringLiteral("invalid"), QStringLiteral("1.0.0")));

    // 2. Trusted URL validation
    CHECK(evw::isTrustedReleaseUrl(QUrl(QStringLiteral("https://github.com/RNK123/EVWLite/releases/download/v1.0.1/EVWLite.AppImage"))));
    CHECK(evw::isTrustedReleaseUrl(QUrl(QStringLiteral("https://objects.githubusercontent.com/github-production-release-asset/123"))));
    CHECK(!evw::isTrustedReleaseUrl(QUrl(QStringLiteral("http://github.com/RNK123/EVWLite/releases/download/v1.0.1/EVWLite.AppImage"))));
    CHECK(!evw::isTrustedReleaseUrl(QUrl(QStringLiteral("https://evil.example.com/EVWLite.AppImage"))));

    // 3. GitHub Release JSON parsing & asset filtering
    const QByteArray sampleJson = R"JSON({
        "tag_name": "v1.2.0",
        "html_url": "https://github.com/RNK123/EVWLite/releases/tag/v1.2.0",
        "body": "## Nouveautés\n- Mise à jour auto",
        "draft": false,
        "prerelease": false,
        "assets": [
            {
                "name": "EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst",
                "size": 430000
            },
            {
                "name": "EVWLite-1.2.0-x86_64.AppImage",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite-1.2.0-x86_64.AppImage",
                "size": 95000000
            },
            {
                "name": "EVWLite-1.2.0-android.apk",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite-1.2.0-android.apk",
                "size": 3700000
            },
            {
                "name": "SHA256SUMS.txt",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/SHA256SUMS.txt",
                "size": 310
            },
            {
                "name": "untrusted.AppImage",
                "browser_download_url": "https://attacker.invalid/untrusted.AppImage",
                "size": 100
            },
            {
                "name": "../evil.AppImage",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/evil.AppImage",
                "size": 100
            },
            {
                "name": "sub/evil.pkg.tar.zst",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/evil.pkg.tar.zst",
                "size": 100
            },
            {
                "name": "bad\\evil.AppImage",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/bad.AppImage",
                "size": 100
            }
        ]
    })JSON";

    const evw::ReleaseInfo rel = evw::parseGitHubReleaseJson(sampleJson);
    CHECK(rel.valid());
    CHECK(rel.version == QStringLiteral("1.2.0"));
    CHECK(rel.assets.size() == 4); // untrusted URL and traversal names filtered out

    const auto appImg = evw::selectDesktopAsset(rel, evw::InstallKind::AppImage);
    CHECK(appImg.has_value());
    CHECK(appImg->name == QStringLiteral("EVWLite-1.2.0-x86_64.AppImage"));

    const auto pacPkg = evw::selectDesktopAsset(rel, evw::InstallKind::PacmanPackage);
    CHECK(pacPkg.has_value());
    CHECK(pacPkg->name == QStringLiteral("EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst"));

    const auto standaloneArch = evw::selectDesktopAsset(rel, evw::InstallKind::Standalone, true);
    CHECK(standaloneArch.has_value());
    CHECK(standaloneArch->name == QStringLiteral("EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst"));

    const auto standaloneGeneric = evw::selectDesktopAsset(rel, evw::InstallKind::Standalone, false);
    CHECK(standaloneGeneric.has_value());
    CHECK(standaloneGeneric->name == QStringLiteral("EVWLite-1.2.0-x86_64.AppImage"));

    const auto shaAsset = evw::findSha256SumsAsset(rel);
    CHECK(shaAsset.has_value());

    // 3b. Direct asset-name safety & fail-closed missing SHA256SUMS.txt checks
    CHECK(evw::isSafeReleaseAssetName(QStringLiteral("EVWLite-1.2.0-x86_64.AppImage")));
    CHECK(!evw::isSafeReleaseAssetName(QString()));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral(".")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("../evil.AppImage")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("sub/evil.pkg.tar.zst")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("sub\\evil.AppImage")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("a..b.AppImage")));

    const QByteArray noSumsJson = R"JSON({
        "tag_name": "v1.2.1",
        "draft": false,
        "prerelease": false,
        "assets": [
            {
                "name": "EVWLite-1.2.1-x86_64.AppImage",
                "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.1/EVWLite-1.2.1-x86_64.AppImage",
                "size": 95000000
            }
        ]
    })JSON";
    const evw::ReleaseInfo noSumsRel = evw::parseGitHubReleaseJson(noSumsJson);
    CHECK(noSumsRel.valid());
    CHECK(noSumsRel.assets.size() == 1);
    CHECK(!evw::findSha256SumsAsset(noSumsRel).has_value());

    // 4. SHA256SUMS.txt parsing
    const QString sums = QStringLiteral(
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa  EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst\n"
        "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB *EVWLite-1.2.0-x86_64.AppImage\n"
        "notahash  EVWLite-1.2.0-android.apk\n");
    CHECK(evw::parseSha256ForAsset(sums, QStringLiteral("EVWLite-1.2.0-cachyos-x86_64_v3.pkg.tar.zst"))
          == QStringLiteral("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    CHECK(evw::parseSha256ForAsset(sums, QStringLiteral("EVWLite-1.2.0-x86_64.AppImage"))
          == QStringLiteral("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
    CHECK(evw::parseSha256ForAsset(sums, QStringLiteral("EVWLite-1.2.0-android.apk")).isEmpty());
    CHECK(evw::parseSha256ForAsset(sums, QStringLiteral("missing.bin")).isEmpty());

    // 5. Unsafe version / asset name rejection & prerelease gating
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("../1.0")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("1.0/foo")));
    CHECK(!evw::isSafeReleaseAssetName(QStringLiteral("1.0\\bar")));
    CHECK(evw::isSafeReleaseAssetName(QStringLiteral("1.2.3")));

    const QByteArray preJson = R"JSON({
        "tag_name": "v2.0.0-beta.1",
        "draft": false,
        "prerelease": true,
        "assets": []
    })JSON";
    const evw::ReleaseInfo preRel = evw::parseGitHubReleaseJson(preJson);
    CHECK(preRel.prerelease);
    CHECK(!preRel.valid());

    std::printf("EVWLite AppUpdater tests passed!\n");
    return 0;
}
