package dev.tinyactors.sxml

import java.lang.ref.PhantomReference
import java.lang.ref.ReferenceQueue
import java.util.Collections
import java.util.IdentityHashMap
import java.util.concurrent.atomic.AtomicBoolean

/*
 * The JNI side of the binding (D238, D342): the natives of
 * src/main/c/sxml_kotlin_core.c, which know no core function. Kotlin fills
 * the frame of the core function it calls in native memory and runs it
 * through sxml_call; core calls Kotlin back through an sxml_call_target.
 */

/** The JNI entry points (sxml_kotlin_core.c). */
internal object Native {
    init {
        val path = System.getProperty("sxml.library.path")
        if (path != null) {
            System.load(path)
        } else if (!loadBundledNativeLibrary()) {
            System.loadLibrary("sxml_kotlin")
        }
    }

    private fun loadBundledNativeLibrary(): Boolean {
        val vmName = (System.getProperty("java.vm.name") ?: "").lowercase()
        val vendor = (System.getProperty("java.vendor") ?: "").lowercase()
        if (vmName.contains("dalvik") || vendor.contains("android")) {
            return false
        }
        val osName = (System.getProperty("os.name") ?: "").lowercase()
        val archName = (System.getProperty("os.arch") ?: "").lowercase()
        val osKey = when {
            osName.contains("linux") -> "linux"
            osName.contains("mac") || osName.contains("darwin") -> "macos"
            osName.contains("win") -> "windows"
            else -> return false
        }
        val archKey = when (archName) {
            "amd64", "x86_64" -> "x86_64"
            "aarch64", "arm64" -> "aarch64"
            else -> return false
        }
        val fileName = when (osKey) {
            "macos" -> "libsxml_kotlin.dylib"
            "windows" -> "libsxml_kotlin.dll"
            else -> "libsxml_kotlin.so"
        }
        val resourcePath = "META-INF/native/$osKey-$archKey/$fileName"
        val bytes = Native::class.java.classLoader
            ?.getResourceAsStream(resourcePath)
            ?.use { it.readBytes() }
            ?: return false

        val digest = java.security.MessageDigest.getInstance("SHA-256").digest(bytes)
        val hash = buildString(16) {
            for (index in 0 until 8) {
                val value = digest[index].toInt() and 0xFF
                append("0123456789abcdef"[value ushr 4])
                append("0123456789abcdef"[value and 0x0F])
            }
        }
        val baseDir = java.io.File(
            System.getProperty("sxml.cache.dir") ?: System.getProperty("java.io.tmpdir"),
            "sxml-native/$osKey-$archKey-$hash",
        )
        baseDir.mkdirs()
        val cachedFile = java.io.File(baseDir, fileName)
        if (!cachedFile.isFile || cachedFile.length() != bytes.size.toLong()) {
            val stagingFile = java.io.File.createTempFile("sxml-", ".tmp", baseDir)
            try {
                stagingFile.writeBytes(bytes)
                try {
                    java.nio.file.Files.move(
                        stagingFile.toPath(),
                        cachedFile.toPath(),
                        java.nio.file.StandardCopyOption.ATOMIC_MOVE,
                        java.nio.file.StandardCopyOption.REPLACE_EXISTING,
                    )
                } catch (_: java.io.IOException) {
                    if (!cachedFile.isFile || cachedFile.length() != bytes.size.toLong()) {
                        java.nio.file.Files.move(
                            stagingFile.toPath(),
                            cachedFile.toPath(),
                            java.nio.file.StandardCopyOption.REPLACE_EXISTING,
                        )
                    }
                }
            } finally {
                if (stagingFile.exists()) {
                    stagingFile.delete()
                }
            }
        }
        System.load(cachedFile.absolutePath)
        return true
    }

    /** Runs core function number [function] (CoreFunction) on the frame at
     *  [frame] (sxml_kotlin_core.c). Returns sxml_call's status; the
     *  function's own is in the frame. */
    @JvmStatic external fun coreCall(function: Int, frame: Long): Int

    /** The address of a direct buffer's memory. */
    @JvmStatic external fun coreAddress(buffer: java.nio.ByteBuffer): Long

    /** A direct buffer over [byteCount] bytes core keeps valid at [address]. */
    @JvmStatic external fun coreView(address: Long, byteCount: Long): java.nio.ByteBuffer

    /** Fills the sxml_call_target at [target] so that its callbacks run
     *  [callbacks], which it holds by a global reference until
     *  [coreTargetRelease]. */
    @JvmStatic external fun coreTarget(target: Long, callbacks: CoreCallbacks)

    /** Drops the reference [coreTarget] took. */
    @JvmStatic external fun coreTargetRelease(target: Long)

    /** The address of the operations table numbered [operations] (CoreOperations). */
    @JvmStatic external fun coreOperations(operations: Int): Long

    /** Runs callback number [callback] (CoreCallback) of the operations
     *  table at [table] on the frame at [frame], as sxml_call_through does.
     *  Returns its status; the callback's own is in the frame. */
    @JvmStatic external fun coreThrough(callback: Int, table: Long, frame: Long): Int
}

/**
 * The backstop for objects that are never closed, as the JavaScript
 * package's FinalizationRegistry (D238). It is what java.lang.ref.Cleaner
 * does, written out over a PhantomReference and a daemon thread, because
 * Android has Cleaner only from API 33 and the binding's minSdk is 24
 * (D247). An action runs once: on [Registration.clean] (close) or after
 * its owner became unreachable.
 */
internal object NativeCleaner {
    private val queue = ReferenceQueue<Any>()
    private val registrations: MutableSet<Registration> = Collections.synchronizedSet(
        Collections.newSetFromMap(IdentityHashMap()),
    )

    class Registration(owner: Any, private val action: Runnable) : PhantomReference<Any>(owner, queue) {
        private val isDone = AtomicBoolean(false)

        fun clean() {
            if (isDone.compareAndSet(false, true)) {
                registrations.remove(this)
                clear()
                action.run()
            }
        }
    }

    init {
        val thread = Thread({
            while (true) {
                try {
                    (queue.remove() as Registration).clean()
                } catch (_: Throwable) {
                    // An action that fails must not stop the others.
                }
            }
        }, "sxml-cleaner")
        thread.isDaemon = true
        thread.start()
    }

    /** Runs action once, at the latest after owner is unreachable. The
     *  action must not refer to owner. */
    fun register(owner: Any, action: Runnable): Registration {
        val registration = Registration(owner, action)
        registrations.add(registration)
        return registration
    }
}
