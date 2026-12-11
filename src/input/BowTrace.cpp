#include "Input/BowTrace.h"

#include <atomic>

#include "PCH.h"

namespace BowInput::BowTrace {
    namespace {
        std::atomic<std::uint64_t> g_frame{0};        // NOSONAR
        std::atomic<DWORD> g_pollThreadId{0};         // NOSONAR
    }

    void BeginFrame() noexcept {
        // The game runs each frame's work, the input poll included, on one of a pool of threads that changes almost
        // every frame (scenario 0, 2026-12-10). "Main" is the thread running the current frame's poll.
        g_pollThreadId.store(::GetCurrentThreadId(), std::memory_order_relaxed);
        g_frame.fetch_add(1, std::memory_order_relaxed);
    }

    std::uint64_t Frame() noexcept { return g_frame.load(std::memory_order_relaxed); }

    bool IsMainThread() noexcept {
        const DWORD poll = g_pollThreadId.load(std::memory_order_relaxed);
        return poll != 0 && poll == ::GetCurrentThreadId();
    }

}
