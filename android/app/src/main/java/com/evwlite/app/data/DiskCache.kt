package com.evwlite.app.data

import android.content.Context
import java.io.File
import java.security.MessageDigest

private const val HEX_DIGITS = "0123456789abcdef"
private const val DEFAULT_MAX_IMAGE_BYTES = 60L * 1024L * 1024L
private const val STALE_TMP_AGE_MS = 600_000L

class DiskCache(context: Context) {
    private val jsonDir = File(context.cacheDir, "evwlite_json").apply { mkdirs() }
    private val imgDir = File(context.cacheDir, "evwlite_img").apply { mkdirs() }
    private val sha256Local = ThreadLocal.withInitial { MessageDigest.getInstance("SHA-256") }

    data class CacheEntry(
        val text: String?,
        val stale: Boolean,
        val etag: String? = null,
        val lastModified: String? = null
    )

    private fun cacheFile(key: String): File = File(jsonDir, "${key.replace('/', '_')}.cache")
    private fun metaFile(key: String): File = File(jsonDir, "${key.replace('/', '_')}.meta")

    fun saveText(key: String, text: String, etag: String? = null, lastModified: String? = null) {
        val target = cacheFile(key)
        saveBytes(target, text.toByteArray(Charsets.UTF_8))
        val meta = metaFile(key)
        val cleanEtag = etag?.trim()?.takeIf { it.isNotEmpty() }
        val cleanMod = lastModified?.trim()?.takeIf { it.isNotEmpty() }
        if (cleanEtag != null || cleanMod != null) {
            val payload = "${cleanEtag.orEmpty()}\n${cleanMod.orEmpty()}"
            saveBytes(meta, payload.toByteArray(Charsets.UTF_8))
        } else {
            runCatching { if (meta.exists()) meta.delete() }
        }
    }

    fun saveBytes(target: File, bytes: ByteArray) {
        if (bytes.isEmpty()) return
        val tmp = File(target.parentFile, "${target.name}.${System.nanoTime()}.tmp")
        runCatching {
            tmp.writeBytes(bytes)
            if (!tmp.renameTo(target)) {
                target.writeBytes(bytes)
                tmp.delete()
            }
        }.onFailure { tmp.delete() }
    }

    fun loadEntry(key: String, maxAgeSeconds: Long): CacheEntry {
        val f = cacheFile(key)
        val lastMod = f.lastModified()
        if (lastMod == 0L) return CacheEntry(null, true)
        val ageSec = (System.currentTimeMillis() - lastMod) / 1000L
        val stale = ageSec > maxAgeSeconds
        val content = runCatching { f.readText(Charsets.UTF_8) }.getOrNull()
        val meta = metaFile(key)
        var etag: String? = null
        var modifiedHeader: String? = null
        if (meta.isFile) {
            val lines = runCatching { meta.readLines(Charsets.UTF_8) }.getOrNull()
            if (lines != null) {
                etag = lines.getOrNull(0)?.trim()?.takeIf { it.isNotEmpty() }
                modifiedHeader = lines.getOrNull(1)?.trim()?.takeIf { it.isNotEmpty() }
            }
        }
        return CacheEntry(content, stale, etag, modifiedHeader)
    }

    fun loadText(key: String, maxAgeSeconds: Long): Pair<String?, Boolean> {
        val entry = loadEntry(key, maxAgeSeconds)
        return entry.text to entry.stale
    }

    fun touch(key: String) {
        runCatching {
            val f = cacheFile(key)
            if (f.exists()) f.setLastModified(System.currentTimeMillis())
        }
    }

    fun delete(key: String) {
        runCatching { cacheFile(key).delete() }
        runCatching { metaFile(key).delete() }
    }

    fun imageFile(url: String): File {
        val md = sha256Local.get() ?: MessageDigest.getInstance("SHA-256")
        md.reset()
        val digest = md.digest(url.toByteArray(Charsets.UTF_8))
        val hexChars = CharArray(digest.size * 2)
        for (i in digest.indices) {
            val v = digest[i].toInt() and 0xFF
            hexChars[i * 2] = HEX_DIGITS[v ushr 4]
            hexChars[i * 2 + 1] = HEX_DIGITS[v and 0x0F]
        }
        return File(imgDir, String(hexChars))
    }

    private class CachedFileStat(val file: File, val length: Long, val mtime: Long)

    fun trimImageCacheIfNeeded(maxBytes: Long = DEFAULT_MAX_IMAGE_BYTES) {
        val files = imgDir.listFiles() ?: return
        val now = System.currentTimeMillis()
        var total = 0L
        val valid = ArrayList<CachedFileStat>(files.size)
        for (f in files) {
            if (!f.isFile) continue
            val mtime = f.lastModified()
            if (f.name.endsWith(".tmp")) {
                if (now - mtime > STALE_TMP_AGE_MS) f.delete()
                continue
            }
            val len = f.length()
            total += len
            valid.add(CachedFileStat(f, len, mtime))
        }
        if (total <= maxBytes) return
        val targetBytes = (maxBytes * 4L) / 5L
        valid.sortBy { it.mtime }
        for (entry in valid) {
            if (total <= targetBytes) break
            if (entry.file.delete()) total -= entry.length
        }
    }
}
