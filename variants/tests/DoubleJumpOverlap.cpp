#ifdef NDEBUG
#undef NDEBUG
#endif
#define SUPERJUMP_TESTING
#include "SuperJump.cpp"
#include <cassert>
#include <cstdio>

// Invoke the actual callback under controlled lock contention without a live host,
// hooking, reading keyboard state, or touching any native player object.
static void overlap(bool focused, int frames, bool owned = true) {
    constexpr uintptr_t player = 0x20000;
    const auto body = owned ? player : player + 0x1000;
    g_currentFrameBody.store(player);
    g_testForeground = focused;
    g_enabled.store(true);
    g_boostRemaining = frames;
    g_contextBlocked = 0;
    g_epochInvalidateRequested = 0;
    g_cancelGeneration = 2591;
    float untouched[4]{0, 0.125f, 0, 0};
    AcquireSRWLockExclusive(&g_eligibilityLock);
    std::thread frame([&] {
        SetLastError(44);
        ConsumeBoostFrame(untouched, body, body + 0x90);
        assert(GetLastError() == 44);
    });
    frame.join();
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    assert(untouched[1] == 0.125f);
}

int main() {
    superjump::PendingActivation pair{};
    pair.armed = true;
    pair.lastPress = 1000;
    overlap(true, 0);
    if (g_cancelGeneration != 2591 || g_contextBlocked)
        superjump::CancelPendingActivation(pair);
    std::printf("idle overlap foreground=1 first_press_preserved=%d generation=%ld invalidate=%ld\n",
                int(pair.armed), g_cancelGeneration, g_epochInvalidateRequested);
    if (!pair.armed || g_epochInvalidateRequested || pair.lastPress != 1000) return 7;
    overlap(true, 5);
    std::printf("queued overlap foreground=1 remaining=%ld generation=%ld invalidate=%ld\n",
                static_cast<long>(g_boostRemaining), g_cancelGeneration, g_epochInvalidateRequested);
    if (g_boostRemaining != 5 || g_contextBlocked || g_cancelGeneration != 2591 || g_epochInvalidateRequested)
        return 8;
    overlap(false, 5);
    assert(!g_boostRemaining && g_contextBlocked && g_epochInvalidateRequested);
    overlap(false, 0);
    assert(g_contextBlocked && g_cancelGeneration == 2592 && g_epochInvalidateRequested);
    overlap(true, 5, false);
    assert(g_boostRemaining == 5 && !g_contextBlocked && g_cancelGeneration == 2591 && !g_epochInvalidateRequested);
    std::puts("queued collision, focus loss and foreign body passed");
#ifndef SJ_PREVIEW5_BASELINE
    // No stale vertical sample can prove airborne eligibility after a stall,
    // a generation change or a switch of controlled body.
    g_deltaBody = g_currentFrameBody.load();
    g_deltaGeneration = 2591;
    g_lastDelta.y = 0.125f;
    g_deltaAt = GetTickCount64();
    assert(SampleJumpLocked({}).delta.y == 0.125f);
    ++g_cancelGeneration;
    assert(!SampleJumpLocked({}).deltaValid);
    --g_cancelGeneration;
    g_deltaAt -= 101;
    assert(SampleJumpLocked({}).delta.y == 0);
    g_deltaAt = GetTickCount64();
    g_currentFrameBody.store(0x40000);
    assert(SampleJumpLocked({}).delta.y == 0);
    std::puts("fresh, expired, wrong generation and wrong body samples passed");
#endif
    return 0;
}
