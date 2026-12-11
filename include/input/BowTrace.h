#pragma once
#include <cstdint>

#include "PCH.h"

// Frame counter and [Trace] lines for the auto attack pipeline (specs/004-auto-attack-rework/contracts/debug-trace.md).
// The counter always runs; the lines exist only in the debug build.
namespace BowInput::BowTrace {

    // Called once at the start of every input poll (PollInputDevicesHook). Records the thread running this frame's poll.
    void BeginFrame() noexcept;

    [[nodiscard]] std::uint64_t Frame() noexcept;

    // True on the thread that ran the current frame's input poll. There is no fixed main thread: the game moves each
    // frame's work across a pool of threads (research R10).
    [[nodiscard]] bool IsMainThread() noexcept;

}

#ifdef INTEGRATEDBOW_DEBUG
    // Line stamped with the current frame.
    #define BOW_TRACE(fmtStr, ...) \
        BOW_DEBUG_LOG("[Trace] f={} " fmtStr, ::BowInput::BowTrace::Frame() __VA_OPT__(, ) __VA_ARGS__)
    // Line stamped with the frame an observation was recorded in.
    #define BOW_TRACE_AT(frame, fmtStr, ...) BOW_DEBUG_LOG("[Trace] f={} " fmtStr, (frame)__VA_OPT__(, ) __VA_ARGS__)
#else
    #define BOW_TRACE(...) ((void)0)
    #define BOW_TRACE_AT(...) ((void)0)
#endif
