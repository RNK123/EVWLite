package com.evwlite.app

import com.evwlite.app.data.ReleaseAsset
import com.evwlite.app.data.ReleaseInfo
import com.evwlite.app.data.UpdateState
import com.evwlite.app.data.UpdateVersionUtils
import com.evwlite.app.data.runUpdateCheck
import java.io.ByteArrayInputStream
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import java.nio.file.Files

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

    @Test
    fun checkForUpdatesResetsCheckingStateOnCancellation() = runBlocking {
        val state = MutableStateFlow<UpdateState>(UpdateState.UpToDate("1.0.0"))
        val started = CompletableDeferred<Unit>()
        val gate = CompletableDeferred<Pair<Int, String>>()

        val job = launch {
            runUpdateCheck(state, "1.0.0", userInitiated = true) { _, _ ->
                started.complete(Unit)
                gate.await()
            }
        }
        started.await()
        assertEquals(UpdateState.Checking, state.value)

        job.cancel(CancellationException("cancelled by caller"))
        job.join()

        assertEquals(UpdateState.UpToDate("1.0.0"), state.value)

        // Subsequent check must not be blocked in Checking state.
        runUpdateCheck(state, "1.0.0", userInitiated = false) { _, _ -> 404 to "" }
        assertEquals(UpdateState.UpToDate("1.0.0"), state.value)
    }

    @Test
    fun assetFileNameSanitizationRejectsPathTraversal() {
        assertTrue(UpdateVersionUtils.isSafeAssetFileName("EVWLite-1.2.0-android.apk"))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName(""))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("   "))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("."))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName(".."))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("../evil.apk"))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("sub/EVWLite.apk"))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("sub\\EVWLite.apk"))
        assertFalse(UpdateVersionUtils.isSafeAssetFileName("evil\u0000.apk"))

        val tempDir = Files.createTempDirectory("evwlite-updates-test").toFile()
        try {
            val safe = UpdateVersionUtils.resolveSafeUpdateFile(tempDir, "EVWLite-1.2.0-android.apk")
            assertNotNull(safe)
            assertTrue(safe!!.canonicalPath.startsWith(tempDir.canonicalPath + File.separator))
            assertNull(UpdateVersionUtils.resolveSafeUpdateFile(tempDir, "../escape.apk"))
            assertNull(UpdateVersionUtils.resolveSafeUpdateFile(tempDir, "a/b.apk"))
        } finally {
            tempDir.deleteRecursively()
        }
    }

    @Test
    fun redirectValidationAllowsTrustedHostsAndRejectsUntrusted() {
        val base = "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite.apk"
        assertEquals(
            "https://objects.githubusercontent.com/github-production-release-asset/123",
            UpdateVersionUtils.validateRedirectLocation(
                base,
                "https://objects.githubusercontent.com/github-production-release-asset/123"
            )
        )
        assertEquals(
            "https://release-assets.githubusercontent.com/github-production-release-asset/456",
            UpdateVersionUtils.validateRedirectLocation(
                base,
                "https://release-assets.githubusercontent.com/github-production-release-asset/456"
            )
        )
        assertNull(UpdateVersionUtils.validateRedirectLocation(base, null))
        assertNull(UpdateVersionUtils.validateRedirectLocation(base, ""))
        assertNull(UpdateVersionUtils.validateRedirectLocation(base, "http://objects.githubusercontent.com/a"))
        assertNull(UpdateVersionUtils.validateRedirectLocation(base, "https://evil.example.com/EVWLite.apk"))
    }

    @Test
    fun bytesToHexMatchesLowercaseExpectedOutput() {
        assertEquals("", UpdateVersionUtils.bytesToHex(byteArrayOf()))
        assertEquals("000f10a5ff", UpdateVersionUtils.bytesToHex(byteArrayOf(0x00, 0x0F, 0x10, 0xA5.toByte(), 0xFF.toByte())))
    }

    @Test
    fun readTextCappedEnforcesMaxByteLimit() {
        val ok = "hello world".toByteArray(Charsets.UTF_8)
        assertEquals("hello world", UpdateVersionUtils.readTextCapped(ByteArrayInputStream(ok), ok.size))
        var failed = false
        try {
            UpdateVersionUtils.readTextCapped(ByteArrayInputStream(ok), ok.size - 1)
        } catch (_: IllegalStateException) {
            failed = true
        }
        assertTrue("Expected readTextCapped to reject oversized input", failed)
    }

    @Test
    fun nonUserInitiatedFailureRestoresPreviousAvailableState() = runBlocking {
        val release = ReleaseInfo(
            tagName = "v1.2.0",
            version = "1.2.0",
            releaseNotes = "notes",
            htmlUrl = "https://github.com/RNK123/EVWLite/releases/tag/v1.2.0",
            prerelease = false,
            draft = false,
            assets = emptyList()
        )
        val apk = ReleaseAsset("EVWLite-1.2.0.apk", "https://github.com/RNK123/EVWLite/releases/download/v1.2.0/EVWLite-1.2.0.apk", 100L)
        val available = UpdateState.Available(release, apk, null)

        val state = MutableStateFlow<UpdateState>(available)
        runUpdateCheck(state, "1.0.0", userInitiated = false) { _, _ -> 500 to "err" }
        assertEquals(available, state.value)

        runUpdateCheck(state, "1.0.0", userInitiated = false) { _, _ -> 200 to "not-json" }
        assertEquals(available, state.value)

        runUpdateCheck(state, "1.0.0", userInitiated = false) { _, _ -> throw RuntimeException("offline") }
        assertEquals(available, state.value)
    }
}
