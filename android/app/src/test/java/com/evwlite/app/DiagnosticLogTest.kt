package com.evwlite.app

import com.evwlite.app.util.DiagnosticLog
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class DiagnosticLogTest {
    @get:Rule
    val tempFolder = TemporaryFolder()

    @Test
    fun `records sanitized entries and rotates cleanly past byte cap`() {
        val logFile = File(tempFolder.root, "diagnostics.log")
        DiagnosticLog.installToFile(logFile, maxSizeBytes = 512L)

        DiagnosticLog.record("ERROR", "portal", "line1\nline2")
        DiagnosticLog.recordThrowable("ERROR", "bridge", IllegalStateException("boom"))

        val lines = DiagnosticLog.readRecent(10, logFile)
        assertEquals(2, lines.size)
        assertTrue(lines[0].contains("ERROR [portal] line1 line2"))
        assertTrue(lines[1].contains("IllegalStateException: boom"))

        DiagnosticLog.record("ERROR", "pad", "A".repeat(600))
        DiagnosticLog.record("ERROR", "fresh", "post_rotate")
        assertTrue(File(tempFolder.root, "diagnostics.log.1").exists())

        val post = DiagnosticLog.readRecent(10, logFile)
        assertEquals(1, post.size)
        assertTrue(post[0].contains("post_rotate"))
    }
}
