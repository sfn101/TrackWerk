#pragma once
// Helper threads that take part of the audio thread's work in each block (specs/synth-cores.md).
// The audio thread stays in charge: run() publishes a list of units, does the work only it may do,
// then takes units itself like any helper, and waits only for units a helper has already started.
// On the audio thread nothing here allocates, locks or prints: one atomic word hands out the units,
// a semaphore post wakes the helpers, which sleep on it between blocks.
#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace pt {

class HelperPool {
public:
    using Work = void (*)(void* ctx, int unit);
    using Mine = void (*)(void* ctx);

    HelperPool() = default;
    HelperPool(const HelperPool&) = delete;
    HelperPool& operator=(const HelperPool&) = delete;
    ~HelperPool() { stop(); }

    // Not on the audio thread, and not while run() may be running.
    void start(int helpers);
    void stop();
    int helpers() const { return int(threads_.size()); }

    // Audio thread: units [0, count) of `work` (count <= 255) go to whichever thread takes them first;
    // `mine` (may be null) runs on this thread right after they are published. Returns when every
    // unit is done.
    void run(int count, Work work, void* ctx, Mine mine, void* mineCtx);

    // How many CPU cores the system reports (at least 1).
    static int cores();

private:
    // gen (16 bits) | count (8) | next unit (8): a claim checks count and generation in one CAS, so a
    // helper waking late never takes a unit of a block it did not see published.
    bool claim(int& unit);
    void helperMain();
    void post(int n);
    void wait();

    std::atomic<uint32_t> state_{0};
    std::atomic<int> done_{0};
    std::atomic<bool> quit_{false};
    uint32_t gen_ = 0;
    Work work_ = nullptr;   // written before the release that publishes a block's units
    void* ctx_ = nullptr;
    void* sem_ = nullptr;
    std::vector<std::thread> threads_;
};

}  // namespace pt
