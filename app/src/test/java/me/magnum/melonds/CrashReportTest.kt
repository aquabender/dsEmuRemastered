package me.magnum.melonds

import me.magnum.melonds.impl.system.CrashReport
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Test
import java.io.ByteArrayOutputStream

class CrashReportTest {
    /** A message like those in Android's records. Each value is a number, a text or another message. */
    private fun message(vararg fields: Pair<Int, Any>): ByteArray = ByteArrayOutputStream().apply {
        fun number(value: Long) {
            var rest = value
            while (rest and 0x7f.inv() != 0L) {
                write((rest and 0x7f or 0x80).toInt())
                rest = rest ushr 7
            }
            write(rest.toInt())
        }
        for ((field, value) in fields) {
            if (value is Number) {
                number(field * 8L)
                number(value.toLong())
            } else {
                val data = value as? ByteArray ?: value.toString().encodeToByteArray()
                number(field * 8L + 2)
                number(data.size.toLong())
                write(data)
            }
        }
    }.toByteArray()

    private fun frame(place: Long, function: String, offset: Int, file: String) = message(1 to place, 4 to function, 5 to offset, 6 to file)

    @Test
    fun `a crash in native code`() {
        val drawing = message(
            1 to 4711, 2 to "FrameRenderThread", 3 to message(1 to "x0", 2 to 7),
            4 to frame(0x1234, "eglSwapBuffers", 12, "/vendor/lib64/egl/libEGL_adreno.so"),
            4 to frame(0xfedcba9876, "", 0, "/data/app/x/base.apk!libmelonDS-android-frontend.so"),
        )
        val record = message(
            2 to "a build of Android", 5 to 4700, 6 to 4711, 9 to "io.github.aquabender.twinleaf.dev",
            10 to message(1 to 11, 2 to "SIGSEGV", 3 to 1, 4 to "SEGV_MAPERR", 8 to 1, 9 to -16),
            15 to message(1 to "null pointer dereference"),
            16 to message(1 to 4700, 2 to message(1 to 4700, 2 to "main", 4 to frame(1, "wrong", 1, "libc.so"))),
            16 to message(1 to 4711, 2 to drawing), 20 to 300,
        )
        assertEquals(
            """
            Signal 11 (SIGSEGV), SEGV_MAPERR, address 0xfffffffffffffff0
            Cause: null pointer dereference
            Thread: FrameRenderThread
            #00 libEGL_adreno.so  eglSwapBuffers+12
            #01 base.apk!libmelonDS-android-frontend.so  0xfedcba9876+0
            """.trimIndent(), CrashReport.describeTombstone(record),
        )
        assertThrows(RuntimeException::class.java) { CrashReport.describeTombstone(record.copyOf(record.size - 1)) }
        assertEquals("", CrashReport.describeTombstone(ByteArray(0)))
    }

    @Test
    fun `an app that hangs`() {
        val record = """
            ----- pid 4700 at 2026-12-28 21:00:00 -----
            Cmd line: io.github.aquabender.twinleaf.dev

            "Signal Catcher" daemon prio=10 tid=2 Runnable
              at wrong(Wrong.java:1)

            "main" prio=5 tid=1 Blocked
              at me.magnum.melonds.Example.wait(Example.kt:12)
              - waiting to lock <0x01> held by thread 9

            "FrameRenderThread" prio=5 tid=9 Native
              native: #00 pc 0001 libc.so (syscall+28)

            ----- end 4700 -----
        """.trimIndent()
        assertEquals(
            """
            "main" prio=5 tid=1 Blocked
              at me.magnum.melonds.Example.wait(Example.kt:12)
              - waiting to lock <0x01> held by thread 9

            "FrameRenderThread" prio=5 tid=9 Native
              native: #00 pc 0001 libc.so (syscall+28)
            """.trimIndent(), CrashReport.describeHang(record),
        )
    }
}
