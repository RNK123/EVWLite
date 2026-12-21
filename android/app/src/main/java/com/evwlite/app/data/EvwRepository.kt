package com.evwlite.app.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Semaphore
import kotlinx.coroutines.sync.withPermit
import kotlinx.coroutines.withContext
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger

private const val WP_BASE_URL = "https://evwsports.com/wp-json/wp/v2"
private const val DEFAULT_MAX_DIM = 1080
private const val TRIM_INTERVAL_SAVES = 25

internal fun computeInSampleSize(height: Int, width: Int, maxDim: Int): Int {
    if (height <= 0 || width <= 0 || maxDim <= 0) return 1
    var inSampleSize = 1
    while (height / inSampleSize > maxDim || width / inSampleSize > maxDim) {
        inSampleSize *= 2
    }
    return inSampleSize
}

class EvwRepository(context: Context) {
    private val cache = DiskCache(context.applicationContext)
    private val memImages = object : LruCache<String, Bitmap>(
        minOf((Runtime.getRuntime().maxMemory() / 1024 / 6).toInt(), 48 * 1024)
    ) {
        override fun sizeOf(key: String, value: Bitmap): Int =
            (value.allocationByteCount / 1024).coerceAtLeast(1)
    }
    private val inFlightImages = ConcurrentHashMap<String, CompletableDeferred<Bitmap?>>()
    private val decodeSemaphore = Semaphore(4)
    private val diskWriteScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val imageSaveCount = AtomicInteger(0)

    @Volatile private var eventsMem: Pair<Long, List<EventSummary>>? = null
    private val eventDetailMem = ConcurrentHashMap<Int, Pair<Long, EventDetail>>()
    @Volatile private var rankingsMem: Pair<Long, List<RankingDivision>>? = null
    private val resultsMem = ConcurrentHashMap<String, Pair<Long, List<ResultEvent>>>()
    @Volatile private var athleteMediaMem: Pair<Long, Map<String, String>>? = null

    fun clearMemoryCache() {
        memImages.evictAll()
    }

    private fun bitmapMemKey(url: String, maxDim: Int): String =
        if (maxDim == DEFAULT_MAX_DIM) url else "$url#$maxDim"

    fun getCachedBitmap(url: String, maxDim: Int = DEFAULT_MAX_DIM): Bitmap? {
        if (url.isEmpty()) return null
        return memImages.get(bitmapMemKey(url, maxDim))
            ?: if (maxDim < DEFAULT_MAX_DIM) memImages.get(url) else null
    }

    private fun httpGetBytes(urlStr: String, bypassCache: Boolean = false): ByteArray {
        val finalUrl = if (bypassCache) {
            val sep = if ('?' in urlStr) '&' else '?'
            "$urlStr${sep}_ts=${System.currentTimeMillis() / 1000L}"
        } else {
            urlStr
        }
        val conn = (URL(finalUrl).openConnection() as HttpURLConnection).apply {
            connectTimeout = 6_000
            readTimeout = 8_000
            instanceFollowRedirects = true
            useCaches = !bypassCache
            setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android) EVWLite/1.0")
            if (bypassCache) {
                setRequestProperty("Cache-Control", "no-cache")
                setRequestProperty("Pragma", "no-cache")
            }
        }
        return conn.useInputBytes()
    }

    private fun HttpURLConnection.useInputBytes(): ByteArray {
        return try {
            if (responseCode !in 200..299) {
                runCatching { errorStream?.close() }
                disconnect()
                throw IOException("HTTP $responseCode")
            }
            // Do not call disconnect() on success so Android's HTTP/2 & Keep-Alive pool reuses the socket.
            inputStream.use { it.readBytes() }
        } catch (t: Throwable) {
            runCatching { disconnect() }
            throw t
        }
    }

    private inline fun <T> fetchWithStaleCache(
        cacheKey: String,
        url: String,
        maxAgeSeconds: Long,
        force: Boolean,
        readMem: () -> Pair<Long, T>?,
        writeMem: (Pair<Long, T>) -> Unit,
        parse: (String) -> T,
        isValid: (T) -> Boolean,
        noinline onCached: ((T) -> Unit)?
    ): T? {
        val now = System.currentTimeMillis()
        val maxAgeMs = maxAgeSeconds * 1000L
        readMem()?.let { (ts, value) ->
            if (!force && now - ts < maxAgeMs) return value
        }
        val (cached, stale) = cache.loadText(cacheKey, maxAgeSeconds)
        val cachedParsed = if (!force && cached != null) {
            parse(cached).also {
                if (isValid(it)) {
                    writeMem(now to it)
                    if (!stale) return it
                    onCached?.invoke(it)
                }
            }
        } else null
        val fresh = runCatching { String(httpGetBytes(url, bypassCache = force), Charsets.UTF_8) }.getOrNull()
        if (fresh != null) {
            val parsed = parse(fresh)
            if (isValid(parsed)) {
                cache.saveText(cacheKey, fresh)
                writeMem(now to parsed)
                return parsed
            }
        }
        return cachedParsed ?: cached?.let(parse)
    }

    suspend fun getEventsList(
        force: Boolean = false,
        onCached: ((List<EventSummary>) -> Unit)? = null
    ): List<EventSummary> = withContext(Dispatchers.IO) {
        fetchWithStaleCache(
            cacheKey = "events_list",
            url = "$WP_BASE_URL/pages?per_page=40&_fields=id,slug,title,modified,link",
            maxAgeSeconds = 300,
            force = force,
            readMem = { eventsMem },
            writeMem = { eventsMem = it },
            parse = EvwParsers::parseEventsList,
            isValid = { it.isNotEmpty() },
            onCached = onCached
        ) ?: emptyList()
    }

    suspend fun getEventDetail(
        eventId: Int,
        force: Boolean = false,
        onCached: ((EventDetail) -> Unit)? = null
    ): EventDetail? = withContext(Dispatchers.IO) {
        fetchWithStaleCache(
            cacheKey = "event_detail_$eventId",
            url = "$WP_BASE_URL/pages/$eventId?_fields=id,slug,title,link,modified,content",
            maxAgeSeconds = 300,
            force = force,
            readMem = { eventDetailMem[eventId] },
            writeMem = { eventDetailMem[eventId] = it },
            parse = EvwParsers::parseEventDetail,
            isValid = { it.id > 0 },
            onCached = onCached
        )
    }

    suspend fun getRankings(
        force: Boolean = false,
        onCached: ((List<RankingDivision>) -> Unit)? = null
    ): List<RankingDivision> = withContext(Dispatchers.IO) {
        fetchWithStaleCache(
            cacheKey = "rankings_html",
            url = "https://evwsports.com/rankings/",
            maxAgeSeconds = 900,
            force = force,
            readMem = { rankingsMem },
            writeMem = { rankingsMem = it },
            parse = EvwParsers::parseRankingsHtml,
            isValid = { it.isNotEmpty() },
            onCached = onCached
        ) ?: emptyList()
    }

    suspend fun getResults(
        promotion: String,
        force: Boolean = false,
        onCached: ((List<ResultEvent>) -> Unit)? = null
    ): List<ResultEvent> = withContext(Dispatchers.IO) {
        val slug = if (promotion == "KOTT") "kott-results" else "evw-results"
        fetchWithStaleCache(
            cacheKey = "results_$promotion",
            url = "$WP_BASE_URL/pages?slug=$slug&_fields=id,modified,content",
            maxAgeSeconds = 300,
            force = force,
            readMem = { resultsMem[promotion] },
            writeMem = { resultsMem[promotion] = it },
            parse = EvwParsers::parseResultsWpJson,
            isValid = { it.isNotEmpty() },
            onCached = onCached
        ) ?: emptyList()
    }

    suspend fun getAthleteMedia(force: Boolean = false): Map<String, String> = withContext(Dispatchers.IO) {
        val now = System.currentTimeMillis()
        athleteMediaMem?.let { (ts, map) ->
            if (!force && now - ts < 86_400_000L) return@withContext map
        }
        val reqs = buildList {
            add("athlete_media_p1" to "$WP_BASE_URL/media?search=Athletes&per_page=100&page=1&_fields=title,source_url")
            for (page in 1..4) {
                add("athlete_media_all_p$page" to "$WP_BASE_URL/media?per_page=100&page=$page&_fields=title,source_url")
            }
        }
        val results = coroutineScope {
            reqs.map { (key, url) ->
                async {
                    val (cached, stale) = cache.loadText(key, 86400)
                    if (!force && !stale && cached != null) {
                        return@async EvwParsers.parseAthleteMediaJson(cached)
                    }
                    val fresh = runCatching { String(httpGetBytes(url, bypassCache = force), Charsets.UTF_8) }.getOrNull()
                    if (fresh != null) {
                        val parsed = EvwParsers.parseAthleteMediaJson(fresh)
                        if (parsed.isNotEmpty()) {
                            cache.saveText(key, fresh)
                            return@async parsed
                        }
                    }
                    cached?.let(EvwParsers::parseAthleteMediaJson) ?: emptyMap()
                }
            }.awaitAll()
        }
        val merged = LinkedHashMap<String, String>()
        for (part in results) {
            for ((k, v) in part) merged.putIfAbsent(k, v)
        }
        if (merged.isNotEmpty()) athleteMediaMem = now to merged
        merged
    }

    private inline fun decodeSampled(
        useRgb565: Boolean,
        maxDim: Int,
        decode: (BitmapFactory.Options) -> Bitmap?
    ): Bitmap? {
        val opts = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        decode(opts)
        if (opts.outWidth <= 0 || opts.outHeight <= 0) return null
        opts.inSampleSize = computeInSampleSize(opts.outHeight, opts.outWidth, maxDim)
        opts.inJustDecodeBounds = false
        if (useRgb565) opts.inPreferredConfig = Bitmap.Config.RGB_565
        return decode(opts)
    }

    private fun decodeSampledBitmap(file: File, useRgb565: Boolean, maxDim: Int): Bitmap? =
        decodeSampled(useRgb565, maxDim) { BitmapFactory.decodeFile(file.absolutePath, it) }

    private fun decodeSampledBitmap(bytes: ByteArray, useRgb565: Boolean, maxDim: Int): Bitmap? =
        decodeSampled(useRgb565, maxDim) { BitmapFactory.decodeByteArray(bytes, 0, bytes.size, it) }

    suspend fun loadBitmap(url: String, maxDim: Int = DEFAULT_MAX_DIM): Bitmap? {
        if (url.isEmpty()) return null
        val memKey = bitmapMemKey(url, maxDim)
        memImages.get(memKey)?.let { return it }

        inFlightImages[memKey]?.let { return it.await() }
        val deferred = CompletableDeferred<Bitmap?>()
        val existing = inFlightImages.putIfAbsent(memKey, deferred)
        if (existing != null) {
            return existing.await()
        }

        val lower = url.lowercase()
        val useRgb565 = lower.endsWith(".jpg") || lower.endsWith(".jpeg") ||
            lower.contains(".jpg?") || lower.contains(".jpeg?")

        diskWriteScope.launch {
            try {
                val file = cache.imageFile(url)
                if (file.exists()) {
                    val decoded = decodeSemaphore.withPermit {
                        decodeSampledBitmap(file, useRgb565, maxDim)
                    }
                    if (decoded != null) {
                        memImages.put(memKey, decoded)
                        deferred.complete(decoded)
                        return@launch
                    }
                }
                val bytes = runCatching { httpGetBytes(url) }.getOrNull()
                if (bytes == null) {
                    deferred.complete(null)
                    return@launch
                }
                val decoded = decodeSemaphore.withPermit {
                    decodeSampledBitmap(bytes, useRgb565, maxDim)
                }
                if (decoded != null) {
                    memImages.put(memKey, decoded)
                }
                // Complete waiters before persisting to flash so UI renders immediately.
                deferred.complete(decoded)
                if (decoded != null) {
                    cache.saveBytes(file, bytes)
                    if (imageSaveCount.incrementAndGet() % TRIM_INTERVAL_SAVES == 0) {
                        cache.trimImageCacheIfNeeded()
                    }
                }
            } catch (_: Throwable) {
                deferred.complete(null)
            } finally {
                inFlightImages.remove(memKey, deferred)
            }
        }
        return deferred.await()
    }
}
