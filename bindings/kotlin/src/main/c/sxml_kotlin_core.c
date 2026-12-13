/*
 * The Kotlin binding's calls into core (D342): three natives that know no
 * core function. Kotlin fills a frame of the function it calls, laid out as
 * CoreLayout.kt says (generated from clang's layouts), in native memory it
 * holds as a direct ByteBuffer, and coreCall runs the function through
 * sxml_call (bindings/host/sxml_call.h). coreAddress gives the address of a
 * direct buffer, for the pointers a frame holds; coreView wraps memory core
 * hands out, such as an output buffer's bytes, for Kotlin to read.
 */
#include "sxml_call.h"

#include <jni.h>
#include <stdint.h>

JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreCall(JNIEnv *environment, jclass owner,
                                                                jint function, jlong frame);
JNIEXPORT jlong JNICALL Java_dev_tinyactors_sxml_Native_coreAddress(JNIEnv *environment,
                                                                    jclass owner, jobject buffer);
JNIEXPORT jobject JNICALL Java_dev_tinyactors_sxml_Native_coreView(JNIEnv *environment,
                                                                   jclass owner, jlong address,
                                                                   jlong byte_count);

/* Runs core function number function on the frame at frame. Returns
   sxml_call's status; the function's own is in the frame. */
JNIEXPORT jint JNICALL Java_dev_tinyactors_sxml_Native_coreCall(JNIEnv *environment, jclass owner,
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

/* A direct buffer over byte_count bytes at address, which Kotlin reads
   while core keeps them valid. */
JNIEXPORT jobject JNICALL Java_dev_tinyactors_sxml_Native_coreView(JNIEnv *environment,
                                                                   jclass owner, jlong address,
                                                                   jlong byte_count) {
    (void)owner;
    return (*environment)->NewDirectByteBuffer(environment, (void *)(intptr_t)address, byte_count);
}
