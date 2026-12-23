package com.evwlite.app.data

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.Settings
import androidx.compose.runtime.Immutable
import androidx.core.content.FileProvider
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.booleanOrNull
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.longOrNull
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileOutputStream
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URI
import java.net.URL
import java.security.MessageDigest
import java.util.zip.GZIPInputStream
import kotlin.coroutines.coroutineContext

@Immutable
data class ReleaseAsset(
    val name: String,
    val downloadUrl: String,
    val size: Long
)

@Immutable
data class ReleaseInfo(
    val tagName: String,
    val version: String,
    val releaseNotes: String,
    val htmlUrl: String,
    val prerelease: Boolean,
    val draft: Boolean,
    val assets: List<ReleaseAsset>
) {
    val isValid: Boolean get() = version.isNotEmpty() && !draft
}

@Immutable
sealed interface UpdateState {
    data object Idle : UpdateState
    data object Checking : UpdateState
    data class UpToDate(val currentVersion: String) : UpdateState
    data class Available(
        val release: ReleaseInfo,
        val apkAsset: ReleaseAsset,
        val shaAsset: ReleaseAsset?
    ) : UpdateState
    data class Downloading(
        val release: ReleaseInfo,
        val progress: Float,
        val bytesRead: Long,
        val totalBytes: Long
    ) : UpdateState
    data class Verifying(val release: ReleaseInfo) : UpdateState
    data class ReadyToInstall(
        val release: ReleaseInfo,
        val apkFile: File,
        val awaitingUnknownSourcesPermission: Boolean = false
    ) : UpdateState
    data class Error(
        val message: String,
        val release: ReleaseInfo? = null
    ) : UpdateState
}

enum class InstallLaunchResult {
    LAUNCHED,
    NEEDS_PERMISSION,
    FAILED
}

object UpdateVersionUtils {
    const val LATEST_RELEASE_API_URL =
        "https://api.github.com/repos/RNK123/EVWLite/releases/latest"
    internal const val MAX_SHA256SUMS_BYTES = 256 * 1024
    private const val HEX_DIGITS = "0123456789abcdef"

    private val jsonParser = Json { ignoreUnknownKeys = true }

    internal fun bytesToHex(bytes: ByteArray): String {
        val chars = CharArray(bytes.size * 2)
        for (i in bytes.indices) {
            val v = bytes[i].toInt() and 0xFF
            chars[i * 2] = HEX_DIGITS[v ushr 4]
            chars[i * 2 + 1] = HEX_DIGITS[v and 0x0F]
        }
        return String(chars)
    }

    internal fun readTextCapped(input: InputStream, maxBytes: Int): String {
        val out = ByteArrayOutputStream(minOf(4096, maxBytes.coerceAtLeast(1)))
        val buf = ByteArray(4096)
        var total = 0
        while (true) {
            val n = input.read(buf)
            if (n < 0) break
            total += n
            if (total > maxBytes) {
                throw IllegalStateException("Réponse trop volumineuse (> $maxBytes octets).")
            }
            out.write(buf, 0, n)
        }
        return out.toString(Charsets.UTF_8.name())
    }

    private data class ParsedVersion(
        val major: Int,
        val minor: Int,
        val patch: Int,
        val prerelease: String
    )

    fun normalizeVersion(raw: String): String {
        var s = raw.trim()
        if (s.startsWith('v') || s.startsWith('V')) {
            s = s.substring(1)
        }
        val plusIdx = s.indexOf('+')
        if (plusIdx >= 0) {
            s = s.substring(0, plusIdx)
        }
        return s.trim()
    }

    private fun parseSemVer(raw: String): ParsedVersion? {
        val norm = normalizeVersion(raw)
        if (norm.isEmpty()) return null
        val dashIdx = norm.indexOf('-')
        val core = if (dashIdx >= 0) norm.substring(0, dashIdx) else norm
        val pre = if (dashIdx >= 0) norm.substring(dashIdx + 1).trim() else ""
        val parts = core.split('.')
        if (parts.isEmpty() || parts.size > 3) return null
        val maj = parts[0].toIntOrNull() ?: return null
        val min = if (parts.size >= 2) (parts[1].toIntOrNull() ?: return null) else 0
        val pat = if (parts.size >= 3) (parts[2].toIntOrNull() ?: return null) else 0
        if (maj < 0 || min < 0 || pat < 0) return null
        return ParsedVersion(maj, min, pat, pre)
    }

    fun compareVersions(a: String, b: String): Int {
        val va = parseSemVer(a)
        val vb = parseSemVer(b)
        if (va == null || vb == null) {
            return normalizeVersion(a).compareTo(normalizeVersion(b))
        }
        if (va.major != vb.major) return va.major.compareTo(vb.major)
        if (va.minor != vb.minor) return va.minor.compareTo(vb.minor)
        if (va.patch != vb.patch) return va.patch.compareTo(vb.patch)
        if (va.prerelease.isEmpty() && vb.prerelease.isEmpty()) return 0
        if (va.prerelease.isEmpty()) return 1
        if (vb.prerelease.isEmpty()) return -1

        val pa = va.prerelease.split('.')
        val pb = vb.prerelease.split('.')
        val n = minOf(pa.size, pb.size)
        for (i in 0 until n) {
            if (pa[i] == pb[i]) continue
            val ia = pa[i].toIntOrNull()
            val ib = pb[i].toIntOrNull()
            return when {
                ia != null && ib != null -> ia.compareTo(ib)
                ia != null -> -1
                ib != null -> 1
                else -> pa[i].compareTo(pb[i])
            }
        }
        return pa.size.compareTo(pb.size)
    }

    fun isNewerVersion(candidate: String, current: String): Boolean {
        if (parseSemVer(candidate) == null || parseSemVer(current) == null) return false
        return compareVersions(candidate, current) > 0
    }

    fun isTrustedReleaseUrl(url: String): Boolean = runCatching {
        val uri = URI(url.trim())
        if (!uri.scheme.equals("https", ignoreCase = true)) return@runCatching false
        val host = uri.host?.lowercase() ?: return@runCatching false
        host == "github.com" ||
            host == "api.github.com" ||
            host == "objects.githubusercontent.com" ||
            host == "release-assets.githubusercontent.com" ||
            host.endsWith(".githubusercontent.com")
    }.getOrDefault(false)

    fun parseGitHubReleaseJson(rawJson: String): ReleaseInfo? = runCatching {
        val root = jsonParser.parseToJsonElement(rawJson).jsonObject
        val tagName = root["tag_name"]?.jsonPrimitive?.contentOrNull?.trim().orEmpty()
        val version = normalizeVersion(tagName)
        val notes = root["body"]?.jsonPrimitive?.contentOrNull?.trim().orEmpty()
        val htmlUrl = root["html_url"]?.jsonPrimitive?.contentOrNull?.trim().orEmpty()
        val prerelease = root["prerelease"]?.jsonPrimitive?.booleanOrNull ?: false
        val draft = root["draft"]?.jsonPrimitive?.booleanOrNull ?: false
        val assets = root["assets"]?.jsonArray?.mapNotNull { elem ->
            val obj = elem.jsonObject
            val name = obj["name"]?.jsonPrimitive?.contentOrNull?.trim().orEmpty()
            val url = obj["browser_download_url"]?.jsonPrimitive?.contentOrNull?.trim().orEmpty()
            val size = obj["size"]?.jsonPrimitive?.longOrNull ?: 0L
            if (name.isNotEmpty() && isTrustedReleaseUrl(url)) {
                ReleaseAsset(name, url, size)
            } else {
                null
            }
        }.orEmpty()
        ReleaseInfo(tagName, version, notes, htmlUrl, prerelease, draft, assets)
    }.getOrNull()?.takeIf { it.isValid }

    fun parseSha256ForAsset(sha256SumsText: String, assetName: String): String? {
        if (assetName.isEmpty()) return null
        for (rawLine in sha256SumsText.lineSequence()) {
            val line = rawLine.trim()
            if (line.isEmpty() || line.startsWith('#')) continue
            val sep = line.indexOf(' ')
            if (sep != 64) continue
            val hash = line.substring(0, 64).lowercase()
            if (!hash.all { it in '0'..'9' || it in 'a'..'f' }) continue
            var filePart = line.substring(sep).trim()
            if (filePart.startsWith('*')) filePart = filePart.substring(1)
            if (filePart == assetName || filePart.endsWith("/$assetName")) {
                return hash
            }
        }
        return null
    }

    fun selectAndroidApkAsset(release: ReleaseInfo): ReleaseAsset? =
        release.assets.firstOrNull { it.name.endsWith(".apk", ignoreCase = true) }

    fun findSha256SumsAsset(release: ReleaseInfo): ReleaseAsset? =
        release.assets.firstOrNull { it.name.equals("SHA256SUMS.txt", ignoreCase = true) }

    internal fun isSafeAssetFileName(name: String): Boolean {
        if (name.isBlank()) return false
        if (name == "." || name == "..") return false
        if (name.contains('/') || name.contains('\\') || name.contains("..") || name.contains('\u0000')) {
            return false
        }
        return true
    }

    internal fun resolveSafeUpdateFile(updatesDir: File, fileName: String): File? {
        if (!isSafeAssetFileName(fileName)) return null
        return runCatching {
            val dirCanonical = updatesDir.canonicalPath
            val candidate = File(updatesDir, fileName)
            val candidateCanonical = candidate.canonicalPath
            if (candidateCanonical.startsWith(dirCanonical + File.separator)) candidate else null
        }.getOrNull()
    }

    internal fun validateRedirectLocation(currentUrl: String, location: String?): String? {
        if (location.isNullOrBlank()) return null
        val resolved = runCatching {
            URI(currentUrl).resolve(location.trim()).toString()
        }.getOrNull() ?: return null
        return resolved.takeIf { isTrustedReleaseUrl(it) }
    }
}

internal suspend fun runUpdateCheck(
    stateFlow: MutableStateFlow<UpdateState>,
    currentVersion: String,
    userInitiated: Boolean,
    fetchReleaseResponse: suspend (url: String, cleanVersion: String) -> Pair<Int, String>
) {
    val previousState = stateFlow.value
    if (previousState is UpdateState.Checking ||
        previousState is UpdateState.Downloading ||
        previousState is UpdateState.Verifying
    ) {
        return
    }
    val cleanCurrent = UpdateVersionUtils.normalizeVersion(currentVersion).ifEmpty { "1.0.0" }
    stateFlow.value = UpdateState.Checking

    try {
        val (code, body) = fetchReleaseResponse(
            UpdateVersionUtils.LATEST_RELEASE_API_URL,
            cleanCurrent
        )

        if (code == 404) {
            stateFlow.value = UpdateState.UpToDate(cleanCurrent)
            return
        }
        if (code !in 200..299) {
            stateFlow.value = if (userInitiated) {
                UpdateState.Error("Impossible de vérifier les mises à jour (HTTP $code).")
            } else {
                if (previousState is UpdateState.Checking) UpdateState.Idle else previousState
            }
            return
        }

        val release = UpdateVersionUtils.parseGitHubReleaseJson(body)
        if (release == null) {
            stateFlow.value = if (userInitiated) {
                UpdateState.Error("Réponse GitHub Releases invalide.")
            } else {
                if (previousState is UpdateState.Checking) UpdateState.Idle else previousState
            }
            return
        }

        val apkAsset = UpdateVersionUtils.selectAndroidApkAsset(release)
        val shaAsset = UpdateVersionUtils.findSha256SumsAsset(release)

        if (UpdateVersionUtils.isNewerVersion(release.version, cleanCurrent) && apkAsset != null) {
            stateFlow.value = UpdateState.Available(release, apkAsset, shaAsset)
        } else {
            stateFlow.value = UpdateState.UpToDate(cleanCurrent)
        }
    } catch (ce: CancellationException) {
        stateFlow.value = if (previousState is UpdateState.Checking) UpdateState.Idle else previousState
        throw ce
    } catch (e: Exception) {
        stateFlow.value = if (userInitiated) {
            UpdateState.Error("Erreur réseau : ${e.localizedMessage ?: "vérification impossible"}")
        } else {
            if (previousState is UpdateState.Checking) UpdateState.Idle else previousState
        }
    }
}

class AppUpdater(private val context: Context) {
    private val appContext = context.applicationContext
    private val _state = MutableStateFlow<UpdateState>(UpdateState.Idle)
    val state: StateFlow<UpdateState> = _state.asStateFlow()

    private fun openGitHubConnection(
        url: String,
        appVersion: String,
        apiJson: Boolean,
        acceptGzip: Boolean = apiJson,
        ifNoneMatch: String? = null
    ): HttpURLConnection {
        var currentUrl = url
        val maxRedirects = 5
        for (hop in 0..maxRedirects) {
            if (!UpdateVersionUtils.isTrustedReleaseUrl(currentUrl)) {
                throw SecurityException("URL non autorisée : $currentUrl")
            }
            val conn = (URL(currentUrl).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                instanceFollowRedirects = false
                connectTimeout = 15_000
                readTimeout = if (apiJson) 15_000 else 120_000
                setRequestProperty("User-Agent", "EVWLite/$appVersion (Android)")
                if (acceptGzip) {
                    setRequestProperty("Accept-Encoding", "gzip")
                }
                if (apiJson) {
                    setRequestProperty("Accept", "application/vnd.github+json")
                    setRequestProperty("X-GitHub-Api-Version", "2022-11-28")
                    if (!ifNoneMatch.isNullOrBlank()) {
                        setRequestProperty("If-None-Match", ifNoneMatch)
                    }
                }
            }
            val code = conn.responseCode
            if (code == HttpURLConnection.HTTP_MOVED_PERM ||
                code == HttpURLConnection.HTTP_MOVED_TEMP ||
                code == HttpURLConnection.HTTP_SEE_OTHER ||
                code == 307 ||
                code == 308
            ) {
                val location = conn.getHeaderField("Location")
                conn.disconnect()
                val nextUrl = UpdateVersionUtils.validateRedirectLocation(currentUrl, location)
                    ?: throw SecurityException("Redirection vers une URL non autorisée.")
                if (hop == maxRedirects) {
                    throw IllegalStateException("Trop de redirections HTTP.")
                }
                currentUrl = nextUrl
                continue
            }
            return conn
        }
        throw IllegalStateException("Trop de redirections HTTP.")
    }

    private fun openDecodedStream(conn: HttpURLConnection, status: Int): InputStream? {
        val raw = if (status in 200..299) conn.inputStream else conn.errorStream
        raw ?: return null
        val enc = conn.contentEncoding
        return if (enc != null && enc.contains("gzip", ignoreCase = true)) {
            GZIPInputStream(raw)
        } else {
            raw
        }
    }

    @Volatile private var cachedReleaseEtag: String? = null
    @Volatile private var cachedReleaseJson: String? = null

    suspend fun checkForUpdates(currentVersion: String, userInitiated: Boolean) {
        runUpdateCheck(
            stateFlow = _state,
            currentVersion = currentVersion,
            userInitiated = userInitiated
        ) { url, cleanCurrent ->
            withContext(Dispatchers.IO) {
                val prevEtag = cachedReleaseEtag
                val prevJson = cachedReleaseJson
                val conn = openGitHubConnection(
                    url = url,
                    appVersion = cleanCurrent,
                    apiJson = true,
                    ifNoneMatch = if (prevJson != null) prevEtag else null
                )
                try {
                    val status = conn.responseCode
                    if (status == HttpURLConnection.HTTP_NOT_MODIFIED && prevJson != null) {
                        return@withContext HttpURLConnection.HTTP_OK to prevJson
                    }
                    val stream = openDecodedStream(conn, status)
                    val text = stream?.bufferedReader(Charsets.UTF_8)?.use { it.readText() }.orEmpty()
                    if (status in 200..299 && text.isNotEmpty()) {
                        cachedReleaseEtag = conn.getHeaderField("ETag")?.trim()?.takeIf { it.isNotEmpty() }
                        cachedReleaseJson = text
                    }
                    status to text
                } finally {
                    conn.disconnect()
                }
            }
        }
    }

    suspend fun downloadUpdate(
        currentVersion: String,
        release: ReleaseInfo,
        apkAsset: ReleaseAsset,
        shaAsset: ReleaseAsset?
    ) {
        if (!UpdateVersionUtils.isTrustedReleaseUrl(apkAsset.downloadUrl)) {
            _state.value = UpdateState.Error("URL de téléchargement non autorisée.", release)
            return
        }
        if (shaAsset == null) {
            _state.value = UpdateState.Error(
                "Fichier SHA256SUMS.txt manquant : mise à jour refusée.",
                release
            )
            return
        }
        if (!UpdateVersionUtils.isTrustedReleaseUrl(shaAsset.downloadUrl)) {
            _state.value = UpdateState.Error("URL de SHA256SUMS.txt non autorisée.", release)
            return
        }
        val updatesDir = File(appContext.cacheDir, "updates").apply { mkdirs() }
        val finalFile = UpdateVersionUtils.resolveSafeUpdateFile(updatesDir, apkAsset.name)
        val partFile = UpdateVersionUtils.resolveSafeUpdateFile(updatesDir, "${apkAsset.name}.part")
        if (finalFile == null || partFile == null) {
            _state.value = UpdateState.Error("Nom de fichier APK invalide.", release)
            return
        }

        val cleanCurrent = UpdateVersionUtils.normalizeVersion(currentVersion).ifEmpty { "1.0.0" }
        _state.value = UpdateState.Downloading(release, 0f, 0L, apkAsset.size)

        try {
            // 1. Fetch expected SHA-256 checksum (mandatory, fail closed).
            val expectedSha: String = withContext(Dispatchers.IO) {
                val conn = openGitHubConnection(shaAsset.downloadUrl, cleanCurrent, apiJson = false, acceptGzip = true)
                try {
                    val status = conn.responseCode
                    if (status !in 200..299) {
                        throw IllegalStateException("Téléchargement de SHA256SUMS.txt échoué (HTTP $status).")
                    }
                    val stream = openDecodedStream(conn, status)
                        ?: throw IllegalStateException("Réponse SHA256SUMS.txt vide.")
                    val sums = stream.use {
                        UpdateVersionUtils.readTextCapped(it, UpdateVersionUtils.MAX_SHA256SUMS_BYTES)
                    }
                    UpdateVersionUtils.parseSha256ForAsset(sums, apkAsset.name)
                        ?: throw IllegalStateException("Empreinte SHA-256 introuvable pour ${apkAsset.name}.")
                } finally {
                    conn.disconnect()
                }
            }

            // 2. Clean older cached APKs/partials and stream new APK while hashing.
            val actualSha = withContext(Dispatchers.IO) {
                updatesDir.listFiles()?.forEach { file ->
                    if (file.isFile && (file.name.endsWith(".apk", ignoreCase = true) ||
                            file.name.endsWith(".part", ignoreCase = true))
                    ) {
                        file.delete()
                    }
                }
                val conn = openGitHubConnection(apkAsset.downloadUrl, cleanCurrent, apiJson = false)
                try {
                    if (conn.responseCode !in 200..299) {
                        throw IllegalStateException("Échec du téléchargement de l'APK (HTTP ${conn.responseCode}).")
                    }
                    val total = conn.contentLengthLong.takeIf { it > 0L } ?: apkAsset.size
                    val digest = MessageDigest.getInstance("SHA-256")
                    val buf = ByteArray(64 * 1024)
                    var readTotal = 0L
                    var lastEmitMs = 0L

                    conn.inputStream.use { input ->
                        FileOutputStream(partFile).use { output ->
                            while (true) {
                                if (!coroutineContext.isActive) throw CancellationException()
                                val n = input.read(buf)
                                if (n < 0) break
                                output.write(buf, 0, n)
                                digest.update(buf, 0, n)
                                readTotal += n

                                val now = System.currentTimeMillis()
                                if (now - lastEmitMs >= 100L || (total > 0L && readTotal >= total)) {
                                    lastEmitMs = now
                                    val progress = if (total > 0L) {
                                        (readTotal.toFloat() / total.toFloat()).coerceIn(0f, 1f)
                                    } else {
                                        0f
                                    }
                                    _state.value = UpdateState.Downloading(release, progress, readTotal, total)
                                }
                            }
                        }
                    }
                    UpdateVersionUtils.bytesToHex(digest.digest())
                } finally {
                    conn.disconnect()
                }
            }

            // 3. Verify integrity.
            _state.value = UpdateState.Verifying(release)
            if (!actualSha.equals(expectedSha, ignoreCase = true)) {
                partFile.delete()
                _state.value = UpdateState.Error("Échec de vérification SHA-256 : APK corrompu.", release)
                return
            }

            if (finalFile.exists()) finalFile.delete()
            if (!partFile.renameTo(finalFile)) {
                partFile.delete()
                _state.value = UpdateState.Error("Impossible de finaliser le fichier APK.", release)
                return
            }
            _state.value = UpdateState.ReadyToInstall(release, finalFile)
        } catch (ce: CancellationException) {
            partFile.delete()
            _state.value = UpdateState.Available(release, apkAsset, shaAsset)
            throw ce
        } catch (e: Exception) {
            partFile.delete()
            _state.value = UpdateState.Error(
                e.localizedMessage ?: "Échec du téléchargement de la mise à jour.",
                release
            )
        }
    }

    fun markAwaitingPermission(release: ReleaseInfo, apkFile: File, awaiting: Boolean = true) {
        _state.value = UpdateState.ReadyToInstall(release, apkFile, awaitingUnknownSourcesPermission = awaiting)
    }

    fun launchApkInstaller(activityContext: Context, apkFile: File): InstallLaunchResult {
        if (!apkFile.exists()) return InstallLaunchResult.FAILED
        if (!activityContext.packageManager.canRequestPackageInstalls()) {
            val permIntent = Intent(
                Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.parse("package:${activityContext.packageName}")
            ).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            return runCatching {
                activityContext.startActivity(permIntent)
                InstallLaunchResult.NEEDS_PERMISSION
            }.getOrDefault(InstallLaunchResult.FAILED)
        }

        return runCatching {
            val apkUri = FileProvider.getUriForFile(
                activityContext,
                "${activityContext.packageName}.fileprovider",
                apkFile
            )
            val installIntent = Intent(Intent.ACTION_VIEW).apply {
                setDataAndType(apkUri, "application/vnd.android.package-archive")
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            activityContext.startActivity(installIntent)
            InstallLaunchResult.LAUNCHED
        }.getOrDefault(InstallLaunchResult.FAILED)
    }
}
