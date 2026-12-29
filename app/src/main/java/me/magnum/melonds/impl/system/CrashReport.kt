package me.magnum.melonds.impl.system

import android.app.ActivityManager
import android.app.ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import android.os.Process
import android.util.Log
import androidx.annotation.RequiresApi
import androidx.core.content.getSystemService
import java.io.File
import java.text.DateFormat
import java.util.Date

/**
 * Why the app ended all of a sudden, for its owner to pass on. Android keeps a record of that, also when the app is updated.
 * The record has all about a crash in native code and about an app that hangs. It leaves out where an exception came from,
 * so the app notes that itself. It also notes a [problem] that it got over, such as a panel that it cannot use.
 */
class CrashReport(private val context: Context) {
    class Record(val title: String, val time: Date, val kind: String, private val read: () -> String?) {
        /** Reads the whole record, so this takes a moment. */
        fun details() = runCatching(read).getOrElse { "The record cannot be read: $it" }.orEmpty().trim()
            .ifEmpty { "Android did not keep any details." }
    }

    private val note = File(context.filesDir, "last_crash.txt")
    private val problemNote = File(context.filesDir, "last_problem.txt")

    /** From now on, an exception that nobody catches leaves a note, and so does each [problem]. Everything else goes on as before. */
    fun watch() {
        watching = this
        val others = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            runCatching { note.writeText("Process ${Process.myPid()}, thread ${thread.name}\n${Log.getStackTraceString(error)}") }
            others?.uncaughtException(thread, error)
        }
    }

    /** The last crash, if it was in the past seven days. */
    fun lastCrash() = (if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) recorded() else noted())?.takeIf(::isRecent)

    /** The last [problem], if it was in the past seven days. */
    fun lastProblem(): Record? {
        if (!problemNote.exists()) return null
        val text = problemNote.readText()
        return Record("Last problem", Date(problemNote.lastModified()), text.substringBefore('\n')) { text.substringAfter('\n') }.takeIf(::isRecent)
    }

    private fun isRecent(record: Record) = System.currentTimeMillis() - record.time.time < 7 * 24 * 60 * 60 * 1000L

    private fun noted() = if (note.exists()) Record("Last crash", Date(note.lastModified()), IN_THE_APP, note::readText) else null

    @RequiresApi(Build.VERSION_CODES.R)
    private fun recorded(): Record? {
        val exits = context.getSystemService<ActivityManager>()?.getHistoricalProcessExitReasons(null, 0, 0).orEmpty()
        return exits.firstNotNullOfOrNull { exit ->
            fun crash(kind: String, read: () -> String?) = Record("Last crash", Date(exit.timestamp), kind, read)
            when (exit.reason) {
                ApplicationExitInfo.REASON_CRASH -> crash(IN_THE_APP) {
                    // The note can be from another crash.
                    note.takeIf { it.exists() }?.readText()?.takeIf { it.startsWith("Process ${exit.pid},") } ?: log(exit.pid)
                }
                ApplicationExitInfo.REASON_CRASH_NATIVE -> crash("An error in native code") {
                    exit.traceInputStream?.use { describeTombstone(it.readBytes()) } ?: exit.toString()
                }
                ApplicationExitInfo.REASON_ANR -> crash("It did not answer any more") {
                    exit.traceInputStream?.use { describeHang(it.bufferedReader().readText()) } ?: exit.toString()
                }
                // In the background, Android ends an app whenever it needs the memory.
                ApplicationExitInfo.REASON_EXIT_SELF, ApplicationExitInfo.REASON_SIGNALED, ApplicationExitInfo.REASON_LOW_MEMORY,
                ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE ->
                    if (exit.importance <= IMPORTANCE_FOREGROUND) crash("It was ended while it was in use", exit::toString) else null
                else -> null
            }
        }
    }

    /** What the app has written into Android's log for crashes. The log is empty after a restart of the device. */
    private fun log(process: Int) = ProcessBuilder("logcat", "-d", "-b", "crash", "-v", "raw", "--pid=$process")
        .redirectErrorStream(true).start().inputStream.bufferedReader().use { it.readText() }

    /** All that somebody needs who looks for the reason. */
    fun text(record: Record): String {
        val format = DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.MEDIUM)
        val app = context.packageManager.getPackageInfo(context.packageName, 0)
        return listOf(
            "Twinleaf DS ${app.versionName}, installed ${format.format(Date(app.lastUpdateTime))}",
            "${Build.MANUFACTURER} ${Build.MODEL}, Android ${Build.VERSION.RELEASE}",
            "${record.title}: ${format.format(record.time)}. ${record.kind}",
            "",
            record.details(),
        ).joinToString("\n")
    }

    companion object {
        private const val IN_THE_APP = "An error in the app"
        @Volatile private var watching: CrashReport? = null

        /** Something went wrong, and the app goes on without it. The owner may only see that a panel stays black, so this says why. */
        fun problem(what: String, error: Throwable) = problem(what, Log.getStackTraceString(error))

        fun problem(what: String, details: String) {
            Log.w("Twinleaf", "$what\n$details")
            watching?.run { runCatching { problemNote.writeText("$what\n$details") } }
        }

        /** The thread that crashed and where it was, out of Android's record of a crash in native code. */
        internal fun describeTombstone(record: ByteArray): String {
            val crash = ProtoMessage(record)
            val signal = crash.messages(10).firstOrNull()
            val thread = crash.messages(16).firstOrNull { it.number(1) == crash.number(6) }?.messages(2)?.firstOrNull()
            return buildList {
                signal?.run {
                    val address = if (number(8) != 0L) ", address 0x${number(9).toULong().toString(16)}" else ""
                    add("Signal ${number(1)} (${text(2)}), ${text(4)}$address")
                }
                crash.text(14).let { if (it.isNotEmpty()) add("Message: $it") }
                crash.messages(15).forEach { add("Cause: ${it.text(1)}") }
                thread?.let { add("Thread: ${it.text(2)}") }
                thread?.messages(4)?.take(40)?.forEachIndexed { index, frame ->
                    val function = frame.text(4).ifEmpty { "0x${frame.number(1).toULong().toString(16)}" }
                    add("#${index.toString().padStart(2, '0')} ${frame.text(6).substringAfterLast('/')}  $function+${frame.number(5)}")
                }
            }.joinToString("\n")
        }

        /** What the threads that matter did when the app hung, out of the list of all threads. */
        internal fun describeHang(record: String): String {
            val threads = record.replace("\r\n", "\n").split("\n\n")
            return listOf("main", "FrameRenderThread", "EmulatorThread").mapNotNull { name ->
                threads.map(String::trimStart).firstOrNull { it.startsWith("\"$name\" ") }?.lines()?.take(40)?.joinToString("\n")
            }.joinToString("\n\n")
        }
    }
}

/** A message in the format of Protocol Buffers. Each field has a number, and holds either a number or a piece of data. */
private class ProtoMessage(bytes: ByteArray) {
    private val numbers = mutableMapOf<Int, Long>()
    private val pieces = mutableMapOf<Int, MutableList<ByteArray>>()

    init {
        var at = 0
        fun number(): Long {
            var value = 0L
            for (shift in 0 until 64 step 7) {
                val byte = bytes[at++].toLong()
                value = value or ((byte and 0x7f) shl shift)
                if (byte >= 0) return value
            }
            throw IllegalArgumentException("not a number")
        }
        while (at < bytes.size) {
            val key = number().toInt()
            val field = key ushr 3
            when (key and 7) {
                0 -> numbers[field] = number()
                1 -> at += 8
                2 -> {
                    val size = number().toInt()
                    pieces.getOrPut(field) { mutableListOf() } += bytes.copyOfRange(at, at + size)
                    at += size
                }
                5 -> at += 4
                else -> throw IllegalArgumentException("unknown field")
            }
        }
    }

    fun number(field: Int) = numbers[field] ?: 0L
    fun text(field: Int) = pieces[field]?.last()?.decodeToString().orEmpty()
    fun messages(field: Int) = pieces[field].orEmpty().map(::ProtoMessage)
}
