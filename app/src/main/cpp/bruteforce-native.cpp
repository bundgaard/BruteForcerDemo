//
// Created by david on 2026-01-29.
//
#include <jni.h>
#include <string>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <atomic>
#include <aaudio/AAudio.h>

#define LOG_TAG "NativeBruteforce"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)


namespace {
    std::atomic<bool> g_thermalThrottle(false);
    std::atomic<bool> g_shouldStop(false);
    std::atomic<uint64_t> g_progress{};

    struct BruteforceContext {
        JavaVM *jvm;
        uint64_t startRange;
        uint64_t endRange;
        char target[32];
        jobject callback;
    };

    void *bruteforce_worker(void *arg) {
        auto *ctx = (static_cast<BruteforceContext *>(arg));
        JNIEnv *env;

        // Attach thread to JVM
        ctx->jvm->AttachCurrentThread(&env, nullptr);

        LOGI("Worker started: %zu to %zu", ctx->startRange, ctx->endRange);

        jclass callbackClass = env->GetObjectClass(ctx->callback);
        jmethodID onProgressMethod = env->GetMethodID(callbackClass, "onProgress", "(J)V");
        jmethodID onFoundMethod = env->GetMethodID(callbackClass, "onFound",
                                                   "(Ljava/lang/String;)V");
        uint64_t candidate = ctx->startRange;
        for (;
                candidate <= ctx->endRange && !g_shouldStop;
                candidate++) {

            // Thermal throttling
            while (g_thermalThrottle && !g_shouldStop) {
                usleep(100000); // Sleep 100ms
            }

            if (g_shouldStop.load()) break;

            // Generate PIN
            char pin[32];
            snprintf(pin, sizeof(pin), "%0zu", candidate);

            // Check match
            if (strcmp(pin, ctx->target) == 0) {
                LOGI("Found match: %s", pin);
                jstring result = env->NewStringUTF(pin);
                env->CallVoidMethod(ctx->callback, onFoundMethod, result);
                env->DeleteLocalRef(result);
                break;
            }

            // Progress update every 1000 attempts
            if (candidate % 100 == 0) {
                env->CallVoidMethod(ctx->callback, onProgressMethod, (jlong) candidate);
                usleep(100'000);
            }

        }


        LOGI("Worker finished at %zu", candidate);

        env->DeleteGlobalRef(ctx->callback);
        delete ctx;

        ctx->jvm->DetachCurrentThread();
        return nullptr;
    }
}
extern "C" {
JNIEXPORT jstring JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_testNative(JNIEnv *env, jobject thiz) {
    long amount_of_cpu = sysconf(_SC_NPROCESSORS_CONF);
    if (amount_of_cpu < 0) {
        amount_of_cpu = 1;
    }
    long online_of_cpu = sysconf(_SC_NPROCESSORS_ONLN);
    if (online_of_cpu < 0) {
        online_of_cpu = 1;
    }
    char cpu_text[64] = {0};
    snprintf(cpu_text, sizeof(cpu_text), "CPU %2ld (online) / %2ld (total)", online_of_cpu,
             amount_of_cpu);
    return env->NewStringUTF(cpu_text);
}
JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_startBruteforce(
        JNIEnv *env,
        jobject thiz,
        jlong startRange,
        jlong endRange,
        jstring target,
        jobject callback) {

    auto *targetStr = env->GetStringUTFChars(target, nullptr);

    auto *ctx = new BruteforceContext();
    env->GetJavaVM(&ctx->jvm);
    ctx->startRange = startRange;
    ctx->endRange = endRange;
    strncpy(ctx->target, targetStr, sizeof(ctx->target) - 1);
    ctx->callback = env->NewGlobalRef(callback);

    env->ReleaseStringUTFChars(target, targetStr);

    g_shouldStop = false;

    pthread_t thread;
    pthread_create(&thread, nullptr, bruteforce_worker, ctx);
    pthread_detach(thread);

    LOGI("Bruteforce started");
}
JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_setThermalThrottle(
        JNIEnv *env,
        jobject thiz,
        jboolean shouldThrottle) {
    g_thermalThrottle = shouldThrottle;
    LOGI("Thermal throttle: %s", shouldThrottle ? "ON" : "OFF");
}

extern "C" JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_stop(
        JNIEnv *env,
        jobject thiz) {
    g_shouldStop = true;
    LOGI("Stop requested");
}
}

