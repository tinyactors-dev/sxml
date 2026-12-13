/*
 * The Kotlin binding's calls into core (D342): natives that know no core
 * function. Kotlin fills a frame of the function it calls, laid out as
 * CoreTypes.kt says (generated from clang's layouts), in native memory it
 * holds as a direct ByteBuffer, and coreCall runs the function through
 * sxml_call (bindings/host/sxml_call.h). coreAddress gives the address of a
 * direct buffer, for the pointers a frame holds; coreView wraps memory core
 * hands out, such as an output buffer's bytes, for Kotlin to read.
 * coreTarget and coreOperations let core call Kotlin back; coreThrough
 * lets Kotlin call an interface core made.
 *
 * The JNI naming convention fixes each native's parameters (the
 * environment and the class, then the Kotlin parameters), so a native may
 * take more than three (docs/C_GUIDELINES.md, "Function signatures").
 */
#include "sxml_call.h"

#include <jni.h>
#include <stdint.h>

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *machine, void *reserved);
// ast-grep-ignore: too-many-parameters
JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreCall(JNIEnv *environment, jclass owner, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                jint function, jlong frame);
JNIEXPORT jlong JNICALL Java_dev_tinyactors_sxml_Native_coreAddress(JNIEnv *environment, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                    jclass owner, jobject buffer);
// ast-grep-ignore: too-many-parameters
JNIEXPORT jobject JNICALL Java_dev_tinyactors_sxml_Native_coreView(JNIEnv *environment, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                   jclass owner, jlong address,
                                                                   jlong byte_count);
// ast-grep-ignore: too-many-parameters
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_coreTarget(JNIEnv *environment, jclass owner, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                  jlong target, jobject callbacks);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_coreTargetRelease(JNIEnv *environment, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                         jclass owner,
                                                                         jlong target);
JNIEXPORT jlong JNICALL Java_dev_tinyactors_sxml_Native_coreOperations(JNIEnv *environment, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                       jclass owner,
                                                                       jint operations);
// ast-grep-ignore: too-many-parameters
JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreThrough(JNIEnv *environment, // NOLINT(readability-identifier-naming): name and signature fixed by JNI
                                                                   jclass owner, jint callback,
                                                                   jlong table, jlong frame);

/* The JNI version the natives need; JNI 1.6 is what Android supports. */
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *machine, void *reserved) {
    (void)machine;
    (void)reserved;
    return JNI_VERSION_1_6;
}

/* Runs core function number function on the frame at frame. Returns
   sxml_call's status; the function's own is in the frame. */
// ast-grep-ignore: too-many-parameters
JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreCall(JNIEnv *environment, jclass owner, // NOLINT(readability-function-size): name and signature fixed by JNI
                                                                jint function, jlong frame) {
    (void)environment;
    (void)owner;
    if (function < 0) {
        return (jint)SXML_STATUS_INVALID_ARGUMENT;
    }
    return (jint)sxml_call((uint32_t)function, (void *)(intptr_t)frame);
}

/* The address of a direct buffer's memory; 0 for any other buffer. */
JNIEXPORT jlong JNICALL Java_dev_tinyactors_sxml_Native_coreAddress(JNIEnv *environment,
                                                                    jclass owner, jobject buffer) {
    (void)owner;
    return (jlong)(intptr_t)(*environment)->GetDirectBufferAddress(environment, buffer);
}

/* Runs a callback core made through a target coreTarget filled: calls
   answer(callback, frame) of the Kotlin object it holds, on the calling
   thread's environment, found through the target's JVM. While a JVM
   exception is pending it makes no JNI call; the callback then stays
   unanswered and fails. */
static void sxml_kotlin_upcall(const sxml_call_target *target, uint32_t callback, void *frame) {
    JavaVM *machine = (JavaVM *)target->runtime;
    JNIEnv *environment = NULL;
    if ((*machine)->GetEnv(machine, (void **)&environment, JNI_VERSION_1_6) != JNI_OK ||
        (*environment)->ExceptionCheck(environment)) {
        return;
    }
    jobject callbacks = target->object;
    jclass callbacks_class = (*environment)->GetObjectClass(environment, callbacks);
    jmethodID answer = (*environment)->GetMethodID(environment, callbacks_class, "answer", "(IJ)V");
    (*environment)->DeleteLocalRef(environment, callbacks_class);
    if (answer != NULL) {
        (*environment)->CallVoidMethod(environment, callbacks, answer, (jint)callback,
                                       (jlong)(intptr_t)frame);
    }
}

/* Fills the sxml_call_target at target: its upcall, this JVM and a global
   reference to callbacks. */
// ast-grep-ignore: too-many-parameters
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_coreTarget(JNIEnv *environment, jclass owner, // NOLINT(readability-function-size): name and signature fixed by JNI
                                                                  jlong target,
                                                                  jobject callbacks) {
    (void)owner;
    sxml_call_target *filled = (sxml_call_target *)(intptr_t)target;
    JavaVM *machine = NULL;
    if ((*environment)->GetJavaVM(environment, &machine) != JNI_OK) {
        return;
    }
    *filled = (sxml_call_target){.upcall = sxml_kotlin_upcall,
                                 .runtime = (void *)machine,
                                 .object = (*environment)->NewGlobalRef(environment, callbacks)};
}

/* Drops the global reference coreTarget took. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_coreTargetRelease(JNIEnv *environment,
                                                                         jclass owner,
                                                                         jlong target) {
    (void)owner;
    sxml_call_target *filled = (sxml_call_target *)(intptr_t)target;
    if (filled->object != NULL) {
        (*environment)->DeleteGlobalRef(environment, filled->object);
        filled->object = NULL;
    }
}

/* The address of the operations table numbered operations; 0 for a number
   out of range. */
JNIEXPORT jlong JNICALL Java_dev_tinyactors_sxml_Native_coreOperations(JNIEnv *environment,
                                                                       jclass owner,
                                                                       jint operations) {
    (void)environment;
    (void)owner;
    const void *table = NULL;
    if (operations < 0 || sxml_call_operations((uint32_t)operations, &table) != SXML_STATUS_OK) {
        return 0;
    }
    return (jlong)(intptr_t)table;
}

/* Runs callback number callback of the operations table at table on the
   frame at frame, as sxml_call_through does: how Kotlin calls an interface
   core made, such as a bundle's resolver. */
// ast-grep-ignore: too-many-parameters
JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreThrough(JNIEnv *environment, // NOLINT(readability-function-size): name and signature fixed by JNI
                                                                   jclass owner, jint callback,
                                                                   jlong table, jlong frame) {
    (void)environment;
    (void)owner;
    if (callback < 0) {
        return (jint)SXML_STATUS_INVALID_ARGUMENT;
    }
    return (jint)sxml_call_through((uint32_t)callback, (const void *)(intptr_t)table,
                                   (void *)(intptr_t)frame);
}

/* A direct buffer over byte_count bytes at address, which Kotlin reads
   while core keeps them valid. */
// ast-grep-ignore: too-many-parameters
JNIEXPORT jobject JNICALL Java_dev_tinyactors_sxml_Native_coreView(JNIEnv *environment, // NOLINT(readability-function-size): name and signature fixed by JNI
                                                                   jclass owner, jlong address,
                                                                   jlong byte_count) {
    (void)owner;
    return (*environment)->NewDirectByteBuffer(environment, (void *)(intptr_t)address, byte_count);
}
