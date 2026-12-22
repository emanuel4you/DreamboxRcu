#ifndef JNI_MINIMAL_H
#define JNI_MINIMAL_H
#include <stdint.h>
typedef uint8_t jboolean;
typedef int32_t jint;
typedef int32_t jsize;
typedef void* jobject;
typedef jobject jclass;
typedef jobject jstring;
struct JNINativeInterface;
typedef const struct JNINativeInterface* JNIEnv;
struct JNINativeInterface {
    void *reserved0, *reserved1, *reserved2, *reserved3;
    jint (*GetVersion)(JNIEnv*);
    void *pad[162];
    jstring (*NewStringUTF)(JNIEnv*, const char*);
    jsize (*GetStringUTFLength)(JNIEnv*, jstring);
    const char* (*GetStringUTFChars)(JNIEnv*, jstring, jboolean*);
    void (*ReleaseStringUTFChars)(JNIEnv*, jstring, const char*);
};
#define JNIEXPORT __attribute__((visibility("default")))
#define JNICALL
#endif
