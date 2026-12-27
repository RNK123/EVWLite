package com.evwlite.app

import com.evwlite.app.ui.RankMovementKind
import com.evwlite.app.ui.athleteInitials
import com.evwlite.app.ui.classifyRankMovement
import com.evwlite.app.ui.cleanDateSubtitle
import com.evwlite.app.ui.formatCountdown
import com.evwlite.app.ui.formatDivisionWithWeight
import com.evwlite.app.ui.formatEventLocalDateTime
import com.evwlite.app.ui.localizePortalActionLabel
import com.evwlite.app.ui.lookupAthletePhoto
import com.evwlite.app.ui.normalizeAthleteNameKey
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant
import java.time.ZoneId

class UiFormattersTest {

    @Test
    fun cleanDateSubtitleStripsTrailingTimezoneAndSeparators() {
        assertEquals("Dec 19, 2026 · 19:00", cleanDateSubtitle("Dec 19, 2026 · 19:00 z"))
        assertEquals("Dec 19, 2026 · 19:00", cleanDateSubtitle("Dec 19, 2026 · 19:00 Z"))
        assertEquals("Dec 19, 2026 · 19:00", cleanDateSubtitle("Dec 19, 2026 · 19:00Z"))
        assertEquals("Dec 19, 2026 · 19:00", cleanDateSubtitle("Dec 19, 2026 · 19:00 UTC"))
        assertEquals("Dec 19, 2026 · 19:00", cleanDateSubtitle("Dec 19, 2026 · 19:00 GMT"))
        assertEquals("Budapest · May 2026", cleanDateSubtitle(" · Budapest · · May 2026 - "))
        assertEquals("2026-12-19 19:00 · Live", cleanDateSubtitle("2026-12-19 19:00Z · Live"))
        assertEquals("", cleanDateSubtitle("   "))
        assertEquals("", cleanDateSubtitle(""))
    }

    @Test
    fun cleanDateSubtitlePreservesWordsEndingInZ() {
        assertEquals("Tomasz Szewczyk vs Carlos Gomez", cleanDateSubtitle("Tomasz Szewczyk vs Carlos Gomez"))
        assertEquals("Graz, Austria", cleanDateSubtitle("Graz, Austria"))
    }

    @Test
    fun athleteInitialsHandlesEdgeCasesAndPunctuation() {
        assertEquals("DL", athleteInitials("Devon Larratt"))
        assertEquals("LS", athleteInitials("Levan Saginashvili"))
        assertEquals("JD", athleteInitials("Jean Claude Van Damme"))
        assertEquals("IR", athleteInitials("Irakli"))
        assertEquals("A", athleteInitials("A"))
        assertEquals("BB", athleteInitials("  Barbora   Bajčiová  "))
        assertEquals("MT", athleteInitials("\"Monster\" Michael Todd"))
        assertEquals("DL", athleteInitials("\"Devon\" Larratt"))
        assertEquals("DL", athleteInitials("« Devon » (Larratt)"))
        assertEquals("VL", athleteInitials("--- Vitaly Laletin ---"))
        assertEquals("?", athleteInitials(""))
        assertEquals("?", athleteInitials("   "))
        assertEquals("?", athleteInitials("---"))
    }

    @Test
    fun formatDivisionWithWeightUsesMapWithoutPartialCollisions() {
        val weights = mapOf(
            "right arm heavyweight" to "(115 kg)",
            "right arm super heavyweight" to "(115+ kg)",
            "right arm light heavyweight" to "(105 kg)"
        )
        assertEquals(
            "Right Arm Super Heavyweight · (115+ kg)",
            formatDivisionWithWeight("Right Arm Super Heavyweight", weights)
        )
        assertEquals(
            "Right Arm Light Heavyweight · (105 kg)",
            formatDivisionWithWeight("Right Arm Light Heavyweight", weights)
        )
        assertEquals(
            "Right Arm Heavyweight · (115 kg)",
            formatDivisionWithWeight("Right Arm Heavyweight", weights)
        )

        val shortKeys = linkedMapOf(
            "heavyweight" to "(115 kg)",
            "super heavyweight" to "(115+ kg)",
            "light heavyweight" to "(105 kg)"
        )
        assertEquals(
            "Super Heavyweight Right · (115+ kg)",
            formatDivisionWithWeight("Super Heavyweight Right", shortKeys)
        )
        assertEquals(
            "Light Heavyweight Left · (105 kg)",
            formatDivisionWithWeight("Light Heavyweight Left", shortKeys)
        )
        assertEquals(
            "Heavyweight Right · (115 kg)",
            formatDivisionWithWeight("Heavyweight Right", shortKeys)
        )
    }

    @Test
    fun formatDivisionWithWeightFallbacksAndAlreadyWeighted() {
        assertEquals("", formatDivisionWithWeight("", emptyMap()))
        assertEquals("", formatDivisionWithWeight("   ", emptyMap()))
        assertEquals("Heavyweight (115 kg)", formatDivisionWithWeight("Heavyweight (115 kg)", emptyMap()))
        assertEquals("242 lb Catchweight", formatDivisionWithWeight("242 lb Catchweight", emptyMap()))
        assertEquals("Right Arm Super Heavyweight · 115+ kg", formatDivisionWithWeight("Right Arm Super Heavyweight", emptyMap()))
        assertEquals("Left Arm Light Heavyweight · 105 kg", formatDivisionWithWeight("Left Arm Light Heavyweight", emptyMap()))
        assertEquals("Right Arm Heavyweight · 115 kg", formatDivisionWithWeight("Right Arm Heavyweight", emptyMap()))
        assertEquals("Women Super Heavyweight · 80+ kg", formatDivisionWithWeight("Women Super Heavyweight", emptyMap()))
        assertEquals("Women Heavyweight · 80+ kg", formatDivisionWithWeight("Women Heavyweight", emptyMap()))
        assertEquals("Right Arm Middleweight · 95 kg", formatDivisionWithWeight("Right Arm Middleweight", emptyMap()))
        assertEquals("Women Middleweight · 70 kg", formatDivisionWithWeight("Women Middleweight", emptyMap()))
        assertEquals("Right Arm Welterweight · 85 kg", formatDivisionWithWeight("Right Arm Welterweight", emptyMap()))
        assertEquals("Left Arm Lightweight · 77 kg", formatDivisionWithWeight("Left Arm Lightweight", emptyMap()))
        assertEquals("Women Lightweight · 60 kg", formatDivisionWithWeight("Women Lightweight", emptyMap()))
        assertEquals("Right Arm Featherweight · 70 kg", formatDivisionWithWeight("Right Arm Featherweight", emptyMap()))
        assertEquals("Exhibition Match", formatDivisionWithWeight("Exhibition Match", emptyMap()))
    }

    @Test
    fun normalizeAndLookupAthletePhoto() {
        assertEquals("barbora bajciova", normalizeAthleteNameKey("  Barbora   Bajčiová "))
        val byKey = mapOf(
            "devon larratt" to "https://cdn/devon.webp",
            "levans" to "https://cdn/levan.webp",
            "ermes" to "https://cdn/ermes.webp"
        )
        val byLast = mapOf("v_laletin" to "https://cdn/vitaly.webp")
        assertEquals("https://cdn/devon.webp", lookupAthletePhoto("Devon Larratt", byKey, byLast))
        assertEquals("https://cdn/levan.webp", lookupAthletePhoto("Levan Saginashvili", byKey, byLast))
        assertEquals("https://cdn/vitaly.webp", lookupAthletePhoto("Vitaly Laletin", byKey, byLast))
        assertEquals("https://cdn/ermes.webp", lookupAthletePhoto("Ermes Gasparini", byKey, byLast))
        assertNull(lookupAthletePhoto("Unknown Athlete", byKey, byLast))
        assertNull(lookupAthletePhoto("   ", byKey, byLast))
    }

    @Test
    fun localizePortalActionLabelsAndRankMovements() {
        assertEquals("Acheter le PPV", localizePortalActionLabel("BUY TICKET", "buy"))
        assertEquals("Acheter le PPV", localizePortalActionLabel("Buy Now", "buy"))
        assertEquals("Regarder", localizePortalActionLabel("WATCH NOW", "watch"))
        assertEquals("Regarder le replay", localizePortalActionLabel("Watch Replay", "watch"))
        assertEquals("Reprendre", localizePortalActionLabel("Continue Watching", "watch"))
        assertEquals("Se connecter", localizePortalActionLabel("Sign In", "signin"))
        assertEquals("Lire plus", localizePortalActionLabel("Read More", "other"))
        assertEquals("Lire moins", localizePortalActionLabel("Read Less", "other"))
        assertEquals("Action perso", localizePortalActionLabel("Action perso", "other"))

        assertEquals(RankMovementKind.UP, classifyRankMovement("▲4"))
        assertEquals(RankMovementKind.UP, classifyRankMovement("+2"))
        assertEquals(RankMovementKind.DOWN, classifyRankMovement("▼1"))
        assertEquals(RankMovementKind.NEW, classifyRankMovement("NEW"))
        assertEquals(RankMovementKind.NONE, classifyRankMovement(""))
    }

    @Test
    fun formatCountdownFormatsDaysHoursAndMinutes() {
        val now = 1_800_000_000_000L
        assertEquals("", formatCountdown(now, now))
        assertEquals("", formatCountdown(now - 1_000L, now))
        assertEquals(
            "31j 16h 38m",
            formatCountdown(now + (31L * 86_400 + 16L * 3_600 + 38L * 60 + 12L) * 1_000L, now)
        )
        assertEquals(
            "2h 05m 09s",
            formatCountdown(now + (2L * 3_600 + 5L * 60 + 9L) * 1_000L, now)
        )
        assertEquals(
            "04m 07s",
            formatCountdown(now + (4L * 60 + 7L) * 1_000L, now)
        )
    }

    @Test
    fun formatEventLocalDateTimeFormatsUtcInZone() {
        assertEquals("", formatEventLocalDateTime(0L, ZoneId.of("UTC")))
        val utcMs = Instant.parse("2027-01-27T13:00:00Z").toEpochMilli()
        val utcFormatted = formatEventLocalDateTime(utcMs, ZoneId.of("UTC"))
        assertTrue(utcFormatted.contains("27"))
        assertTrue(utcFormatted.contains("2027"))
        assertTrue(utcFormatted.contains("13:00"))
        assertTrue(formatEventLocalDateTime(utcMs, ZoneId.of("Asia/Almaty")).contains("18:00"))
    }
}
