package com.evwlite.app

import com.evwlite.app.data.UpdateVersionUtils
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class AppUpdaterTest {

    @Test
    fun semVerComparisonAndNormalization() {
        assertEquals("1.2.3", UpdateVersionUtils.normalizeVersion("v1.2.3"))
        assertEquals("2.0.1", UpdateVersionUtils.normalizeVersion(" V2.0.1+42 "))
        assertTrue(UpdateVersionUtils.compareVersions("1.0.1", "1.0.0") > 0)
        assertTrue(UpdateVersionUtils.compareVersions("1.2.0", "1.1.9") > 0)
        assertTrue(UpdateVersionUtils.compareVersions("2.0.0", "1.9.9") > 0)
        assertEquals(0, UpdateVersionUtils.compareVersions("v1.0.0", "1.0.0"))
        assertTrue(UpdateVersionUtils.compareVersions("1.0.0", "1.0.0-beta.1") > 0)
        assertTrue(UpdateVersionUtils.compareVersions("1.0.0-beta.2", "1.0.0-beta.1") > 0)
        assertTrue(UpdateVersionUtils.isNewerVersion("v1.1.0", "1.0.0"))
        assertFalse(UpdateVersionUtils.isNewerVersion("v1.0.0", "1.0.0"))
        assertFalse(UpdateVersionUtils.isNewerVersion("v0.9.9", "1.0.0"))
        assertFalse(UpdateVersionUtils.isNewerVersion("not-a-version", "1.0.0"))
    }

    @Test
    fun trustedReleaseUrlValidation() {
        assertTrue(
            UpdateVersionUtils.isTrustedReleaseUrl(
                "https://github.com/RNK123/EVWLite/releases/download/v1.0.1/EVWLite-1.0.1-android.apk"
            )
        )
        assertTrue(
            UpdateVersionUtils.isTrustedReleaseUrl(
                "https://objects.githubusercontent.com/github-production-release-asset/123"
            )
        )
        assertFalse(
            UpdateVersionUtils.isTrustedReleaseUrl(
                "http://github.com/RNK123/EVWLite/releases/download/v1.0.1/EVWLite.apk"
            )
        )
        assertFalse(
            UpdateVersionUtils.isTrustedReleaseUrl("https://evil.example.com/EVWLite.apk")
        )
    }

    @Test
    fun parsesGitHubReleaseAndFiltersUntrustedAssets() {
        val sampleJson = """
            {
              "tag_name": "v1.2.0",
              "html_url": "https://github.com/RNK123/EVWLite/releases/tag/v1.2.0",
              "body": "Notes de version",
              "draft": false,
              "prerelease": false,
              "assets": [
                {
                  "name": "EVWLite-1.2.0-android.apk",
                  "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite-1.2.0-android.apk",
                  "size": 3700000
                },
                {
                  "name": "SHA256SUMS.txt",
                  "browser_download_url": "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/SHA256SUMS.txt",
                  "size": 256
                },
                {
                  "name": "spoofed.apk",
                  "browser_download_url": "https://attacker.invalid/spoofed.apk",
                  "size": 100
                }
              ]
            }
        """.trimIndent()

        val rel = UpdateVersionUtils.parseGitHubReleaseJson(sampleJson)
        assertNotNull(rel)
        assertEquals("1.2.0", rel!!.version)
        assertEquals(2, rel.assets.size)

        val apk = UpdateVersionUtils.selectAndroidApkAsset(rel)
        assertNotNull(apk)
        assertEquals("EVWLite-1.2.0-android.apk", apk!!.name)
        assertNotNull(UpdateVersionUtils.findSha256SumsAsset(rel))
    }

    @Test
    fun parsesSha256SumsText() {
        val sums = """
            aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa  EVWLite-1.2.0-android.apk
            BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB *EVWLite-1.2.0-x86_64.AppImage
            short  EVWLite-bad.apk
        """.trimIndent()

        assertEquals(
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
            UpdateVersionUtils.parseSha256ForAsset(sums, "EVWLite-1.2.0-android.apk")
        )
        assertEquals(
            "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
            UpdateVersionUtils.parseSha256ForAsset(sums, "EVWLite-1.2.0-x86_64.AppImage")
        )
        assertNull(UpdateVersionUtils.parseSha256ForAsset(sums, "EVWLite-bad.apk"))
        assertNull(UpdateVersionUtils.parseSha256ForAsset(sums, "missing.apk"))
    }
}
