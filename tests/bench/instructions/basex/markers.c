#include <jni.h>
#include <valgrind/callgrind.h>

JNIEXPORT void JNICALL Java_BaseXBench_begin(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    CALLGRIND_START_INSTRUMENTATION;
    CALLGRIND_TOGGLE_COLLECT;
}

JNIEXPORT void JNICALL Java_BaseXBench_end(JNIEnv *env, jclass type, jboolean dump) {
    (void)env;
    (void)type;
    CALLGRIND_TOGGLE_COLLECT;
    if (dump) {
        CALLGRIND_DUMP_STATS;
    }
    CALLGRIND_STOP_INSTRUMENTATION;
}
