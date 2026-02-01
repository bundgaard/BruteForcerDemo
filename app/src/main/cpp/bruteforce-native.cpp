//
// Created by david on 2026-01-29.
//
#include <jni.h>
#include <android/log.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>
#include <mutex>


#define LOG_TAG "NativeBruteforce"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace generator {
    constexpr char digits[] = "0123456789";

    class Pattern {
        std::vector<char> _indexHolder{};
        std::vector<char> _buffer{};
        size_t _length{};
        bool _exhausted{};

        void Increment() {
            const auto base = std::size(digits);
            const auto upper_bound = static_cast<int32_t>(_indexHolder.size());
            for (int32_t i{upper_bound}; i >= 0; --i) {
                _indexHolder[i]++;
                if (_indexHolder[i] < base) {
                    _buffer[i] = digits[_indexHolder[i]];
                    return;
                }
                _buffer[i] = digits[0];
                _indexHolder[i] = 0;
            }
            _exhausted = true;
        }

    public:
        explicit Pattern(size_t length) : _indexHolder(length, '\0'), _length(length) {}

        virtual ~Pattern() = default;

        Pattern(const Pattern &) = delete;

        Pattern &operator=(const Pattern &) = delete;

        Pattern(Pattern &&) = delete;

        Pattern &operator=(Pattern &&) = delete;

        bool Next(char *holder, size_t len) {
            if (_exhausted || len < _indexHolder.size()) {
                return false;
            }

            const auto count = static_cast<int32_t>(_indexHolder.size());
            for (int32_t i{}; i < count; ++i) {
                holder[i] = digits[_indexHolder[i]];
            }
            Increment();
            return true;
        }
    };
}

namespace {
    std::atomic<bool> g_shouldStop(false);
    std::atomic<uint64_t> g_current_progress{};
    std::vector<std::thread> g_workers{};
    std::thread g_ui_worker{};
    std::atomic<bool> g_found{false};
    std::mutex g_mu_result{};
    std::string g_result_pin{}; // protected by mutex
    std::atomic<int> g_active_workers{};
    std::atomic<uint64_t> g_total_work{0};
    std::atomic<uint64_t> g_completed_work{0};


    void ui_dispatcher(JavaVM *jvm, jobject callback, int32_t worker_count) {
        JNIEnv *env{nullptr};
        if (jvm->AttachCurrentThread(&env, nullptr) != JNI_OK || env == nullptr) {
            return;
        }


        jclass callbackClass = env->GetObjectClass(callback);
        jmethodID onProgressMethod = env->GetMethodID(callbackClass, "onProgress",
                                                      "(JJJ)V"); // current, total, rate
        jmethodID onFoundMethod = env->GetMethodID(callbackClass, "onFound",
                                                   "(Ljava/lang/String;)V");

        if (onProgressMethod == nullptr || onFoundMethod == nullptr) {
            env->DeleteGlobalRef(callback);
            jvm->DetachCurrentThread();
            return;
        }

        uint64_t last_completed{0};
        auto last_time = std::chrono::steady_clock::now();
        uint64_t rate{};


        while (!g_shouldStop.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            auto now = std::chrono::steady_clock::now();
            uint64_t completed = g_completed_work.load();
            uint64_t total = g_total_work.load();
            auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    now - last_time).count();
            if (elapsed_ms > 0) {
                const auto delta = completed - last_completed;
                rate = (delta * 1000) / elapsed_ms;
            }

            last_completed = completed;
            last_time = now;
            env->CallVoidMethod(callback, onProgressMethod, (jlong) completed, (jlong) total,
                                (jlong) rate);
        }

        if (g_found.load()) {
            std::string pin;
            {
                std::lock_guard lock(g_mu_result);
                pin = g_result_pin;
            }
            jstring result = env->NewStringUTF(pin.c_str());
            if (result != nullptr) {
                env->CallVoidMethod(callback, onFoundMethod, result);
                env->DeleteLocalRef(result);
            }
        }

        env->DeleteGlobalRef(callback);
        jvm->DetachCurrentThread();

    }

    void
    bruteforce_worker(int worker_id, uint64_t start_range, uint64_t end_range, std::string target) {
        std::array<char, 8> pin{'0', '0', '0', '0', '\0', '\0', '\0', '\0'};
        const auto target_base = std::strtoul(target.c_str(), nullptr, 10);
        uint64_t cnt{};
        LOGI("Worker started: %zu to %zu", start_range, end_range);
        for (uint64_t candidate = start_range;
             candidate <= end_range && !g_shouldStop.load(); ++candidate) {

            pin[0] = '0' + ((candidate / 1000) % 10);
            pin[1] = '0' + ((candidate / 100) % 10);
            pin[2] = '0' + ((candidate / 10) % 10);
            pin[3] = '0' + (candidate % 10);
//            const auto len = snprintf(pin.data(), pin.size(), "%04llu",
//                                      (unsigned long long) candidate);
            if ((cnt + 1) % 100 == 0) {
                LOGI("Trying %s PIN", (const char *) pin.data());
            }


            if (target_base == candidate/*sv == target*/) {
                {
                    std::string_view sv(pin.data(), 4);
                    std::lock_guard lock(g_mu_result);

                    g_result_pin.assign(sv.begin(), sv.end());
                }
                g_found.store(true);
                g_shouldStop.store(true);
                g_active_workers.fetch_sub(1);
                return;
            }
            g_current_progress.fetch_add(1);
            cnt++;
            g_completed_work.fetch_add(1);
        }
        if (g_active_workers.fetch_sub(1) == 1) {
            g_shouldStop.store(true);
        }

        LOGI("Worker finished: %llu to %llu",
             (unsigned long long) start_range,
             (unsigned long long) end_range);
    }

    struct CPUInfo {
        long cpu_online{};
        long cpu_total{};
    };

    void GetCPUInfo(CPUInfo &cpu_info) {
        cpu_info.cpu_total = sysconf(_SC_NPROCESSORS_CONF);
        if (cpu_info.cpu_total < 0) {
            cpu_info.cpu_total = 1;
        }

        cpu_info.cpu_online = sysconf(_SC_NPROCESSORS_ONLN);
        if (cpu_info.cpu_online < 0) {
            cpu_info.cpu_online = 1;
        }
    }
}

extern "C" {


JNIEXPORT jstring JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_testNative(JNIEnv *env, jobject thiz) {
    CPUInfo cpu_info{};
    GetCPUInfo(cpu_info);
    std::array<char, 0x40> cpu_text{};
    snprintf(cpu_text.data(), cpu_text.size(), "CPU %2ld (online) / %2ld (total)",
             cpu_info.cpu_online,
             cpu_info.cpu_total);
    return env->NewStringUTF(cpu_text.data());
}
JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_startBruteforce(
        JNIEnv *env,
        jobject thiz,
        jlong startRange,
        jlong endRange,
        jstring target,
        jobject callback) {
    if (target == nullptr || callback == nullptr) {
        return;
    }

    auto *targetStr = env->GetStringUTFChars(target, nullptr);
    if (targetStr == nullptr) {
        return;
    }
    std::string targetCopy(targetStr);
    env->ReleaseStringUTFChars(target, targetStr);

    JavaVM *vm = nullptr;
    env->GetJavaVM(&vm);

    auto globalCallback = env->NewGlobalRef(callback);

    g_shouldStop.store(false);
    g_found.store(false);
    g_current_progress.store(0);
    g_result_pin.clear();
    g_workers.clear();

    CPUInfo cpu_info{};
    GetCPUInfo(cpu_info);


    const long threadCount = cpu_info.cpu_online;
    if (threadCount <= 0) {
        env->DeleteGlobalRef(globalCallback);
        return;
    }

    const auto total = static_cast<uint64_t>(endRange - startRange + 1);
    const uint64_t chunkSize = total / threadCount;
    const uint64_t remainder = total % threadCount;

    auto currentStart = static_cast<uint64_t>(startRange);
    g_total_work.store(total);
    g_completed_work.store(0);
    g_active_workers.store(threadCount);
    g_workers.reserve(threadCount);

    for (int i = 0; i < threadCount; ++i) {
        uint64_t thisChunk = chunkSize + (static_cast<uint64_t>(i) < remainder ? 1 : 0);
        uint64_t thisEnd = currentStart + thisChunk - 1;
        LOGI("Worker %d: %llu - %llu", i, (unsigned long long) currentStart,
             (unsigned long long) thisEnd);
        g_workers.emplace_back(bruteforce_worker, i, currentStart, thisEnd, targetCopy);
        currentStart = thisEnd + 1;
    }

    g_ui_worker = std::thread(ui_dispatcher, vm, globalCallback, threadCount);


    LOGI("Started %ld workers + UI Dispatcher", threadCount);
}
JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_setThermalThrottle(
        JNIEnv *env,
        jobject thiz,
        jboolean shouldThrottle) {
    LOGI("Thermal throttle: %s", shouldThrottle ? "ON" : "OFF");
}

extern "C" JNIEXPORT void JNICALL
Java_im_overcla_bruteforcerdemo_NativeBruteforcer_stop(
        JNIEnv *env,
        jobject thiz) {
    g_shouldStop.store(true);
    for (auto &w: g_workers) {
        if (w.joinable()) {
            w.join();
        }
    }
    g_workers.clear();
    if (g_ui_worker.joinable()) {
        g_ui_worker.join();
    }
    LOGI("Stop requested");
}
}

