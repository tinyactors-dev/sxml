/*
 * The natives of BaseXBench.java: they bracket a measured region for
 * callgrind. JNI's naming convention fixes their names and parameters
 * (the environment and the class, then the Java parameters).
 */
#include <jni.h>
#include <valgrind/callgrind.h>

// NOLINTNEXTLINE(readability-identifier-naming): JNI fixes the name of BaseXBench.begin's native.
JNIEXPORT void JNICALL Java_BaseXBench_begin(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    CALLGRIND_START_INSTRUMENTATION;
    CALLGRIND_TOGGLE_COLLECT;
}

// NOLINTNEXTLINE(readability-identifier-naming): JNI fixes the name of BaseXBench.end's native.
JNIEXPORT void JNICALL Java_BaseXBench_end(JNIEnv *env, jclass type, jboolean dump) {
    (void)env;
    (void)type;
    CALLGRIND_TOGGLE_COLLECT;
    if (dump) {
        CALLGRIND_DUMP_STATS;
    }
    CALLGRIND_STOP_INSTRUMENTATION;
}
