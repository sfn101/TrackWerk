#include "helper_pool.h"

#include <algorithm>
#include <climits>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#endif

namespace pt {

int HelperPool::cores() {
    const unsigned n = std::thread::hardware_concurrency();
    return n == 0 ? 1 : int(n);
}

void HelperPool::start(int helpers) {
    stop();
    helpers = std::clamp(helpers, 0, 16);
    if (helpers == 0) return;
#ifdef _WIN32
    sem_ = CreateSemaphoreW(nullptr, 0, LONG_MAX, nullptr);
    if (!sem_) return;
#else
    auto* s = new sem_t;
    if (sem_init(s, 0, 0) != 0) { delete s; return; }
    sem_ = s;
#endif
    quit_.store(false);
    for (int i = 0; i < helpers; ++i) threads_.emplace_back([this] { helperMain(); });
}

void HelperPool::stop() {
    if (threads_.empty() && !sem_) return;
    quit_.store(true);
    post(int(threads_.size()));
    for (auto& t : threads_) t.join();
    threads_.clear();
#ifdef _WIN32
    if (sem_) CloseHandle(static_cast<HANDLE>(sem_));
#else
    if (sem_) { sem_destroy(static_cast<sem_t*>(sem_)); delete static_cast<sem_t*>(sem_); }
#endif
    sem_ = nullptr;
}

void HelperPool::post(int n) {
    if (!sem_ || n <= 0) return;
#ifdef _WIN32
    ReleaseSemaphore(static_cast<HANDLE>(sem_), n, nullptr);
#else
    for (int i = 0; i < n; ++i) sem_post(static_cast<sem_t*>(sem_));   // async-signal-safe, no lock
#endif
}

void HelperPool::wait() {
#ifdef _WIN32
    WaitForSingleObject(static_cast<HANDLE>(sem_), INFINITE);
#else
    while (sem_wait(static_cast<sem_t*>(sem_)) != 0) {}
#endif
}

bool HelperPool::claim(int& unit) {
    uint32_t s = state_.load(std::memory_order_acquire);
    for (;;) {
        const uint32_t next = s & 0xFFu, count = (s >> 8) & 0xFFu;
        if (next >= count) return false;
        if (state_.compare_exchange_weak(s, s + 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
            unit = int(next);
            return true;
        }
    }
}

void HelperPool::helperMain() {
    // shortcut: a raised priority where the OS grants it without rights; real-time scheduling for the
    // app's helpers is decided when this moves into the app (specs/synth-cores.md).
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#else
    sched_param p{};
    p.sched_priority = 1;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);   // fails quietly without the right
#endif
    for (;;) {
        wait();
        if (quit_.load()) return;
        int unit;
        while (claim(unit)) {
            work_(ctx_, unit);
            done_.fetch_add(1, std::memory_order_release);
        }
    }
}

void HelperPool::run(int count, Work work, void* ctx, Mine mine, void* mineCtx) {
    count = std::clamp(count, 0, 255);
    work_ = work;
    ctx_ = ctx;
    done_.store(0, std::memory_order_relaxed);
    gen_ = (gen_ + 1) & 0xFFFFu;
    state_.store(gen_ << 16 | uint32_t(count) << 8, std::memory_order_release);
    post(std::min(count, helpers()));
    if (mine) mine(mineCtx);
    int unit;
    while (claim(unit)) {
        work(ctx, unit);
        done_.fetch_add(1, std::memory_order_release);
    }
    while (done_.load(std::memory_order_acquire) < count) std::this_thread::yield();
}

}  // namespace pt
