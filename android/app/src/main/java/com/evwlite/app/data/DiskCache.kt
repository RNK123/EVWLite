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

    fun saveText(key: String, text: String) {
        val target = File(jsonDir, "${key.replace('/', '_')}.cache")
        saveBytes(target, text.toByteArray(Charsets.UTF_8))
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

    fun loadText(key: String, maxAgeSeconds: Long): Pair<String?, Boolean> {
        val f = File(jsonDir, "${key.replace('/', '_')}.cache")
        val lastMod = f.lastModified()
        if (lastMod == 0L) return null to true
        val ageSec = (System.currentTimeMillis() - lastMod) / 1000L
        val stale = ageSec > maxAgeSeconds
        val content = runCatching { f.readText(Charsets.UTF_8) }.getOrNull()
        return content to stale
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
