#pragma once

#include "AngelsMovementWitness.h"

#include <PalmMenuModeContract.h>
#include <cstring>
#include <span>

namespace superjump::angels {

enum class Region { Code, Slot, Bridge };
using CheckRegion = bool (*)(Region, uintptr_t, uintptr_t, size_t);

inline bool WindowsRegion(Region region, uintptr_t module, uintptr_t at, size_t size) {
    switch (region) {
    case Region::Code:
        return native_memory::Region(at, size, module, MEM_IMAGE, PAGE_EXECUTE_READ);
    case Region::Slot:
        return menu60::WritableSlot(module, at, size);
    case Region::Bridge:
        return menu60::PrivateExecutable(nullptr, at, size);
    }
    return false;
}

inline uintptr_t Relative(uintptr_t next, const std::uint8_t* operand) {
    std::int32_t displacement{};
    std::memcpy(&displacement, operand, sizeof(displacement));
    return static_cast<uintptr_t>(static_cast<std::int64_t>(next) + displacement);
}

inline uintptr_t RelayTarget(const std::uint8_t* relay) {
    if (std::memcmp(relay, menu60::kAbsoluteJump.data(), menu60::kAbsoluteJump.size()))
        return 0;
    uintptr_t target{};
    std::memcpy(&target, relay + menu60::kAbsoluteJump.size(), sizeof(target));
    return target;
}

template<size_t N>
bool MatchCode(const boss::Reader& read, CheckRegion region, uintptr_t owner, uintptr_t at,
               const std::array<std::uint8_t, N>& expected) {
    std::array<std::uint8_t, N> live{};
    return region(Region::Code, owner, at, N) && read.Get(at, live) && live == expected;
}

struct Lane {
    uintptr_t entry, targetSlot, originalSlot, menuHandler;
    const std::array<std::uint8_t, 7>& stock;
};

struct LaneSample {
    uintptr_t outer{}, inner{};
    std::array<std::uint8_t, 7> entry{};
    std::array<std::uint8_t, 2 * menu60::kAbsoluteSpan> outerBridge{};
    menu60::StepperBridge nativeBridge{};
    bool operator==(const LaneSample&) const = default;
};

template<size_t N>
struct HandlerSample {
    uintptr_t address{};
    std::array<std::uint8_t, N> code{};
    bool operator==(const HandlerSample&) const = default;
};

template<size_t N, size_t K>
bool VerifyLane(const boss::Reader& read, CheckRegion region, uintptr_t menu, uintptr_t angelsModule,
                const Lane& lane, const CodeShape<N, K>& handlerShape,
                size_t slotInstruction, HandlerSample<N>& handler) {
    const auto sample = [&](LaneSample& state, HandlerSample<N>& live) {
        uintptr_t target{};
        if (!read.Get(menu + lane.targetSlot, target) || target != lane.entry ||
            !read.Get(menu + lane.originalSlot, state.outer) ||
            !region(Region::Bridge, 0, state.outer, state.outerBridge.size()) ||
            !read.Get(state.outer, state.outerBridge) || !read.Get(lane.entry, state.entry) ||
            state.entry[0] != 0xE9 ||
            std::memcmp(state.entry.data() + 5, lane.stock.data() + 5, 2) ||
            Relative(lane.entry + 5, state.entry.data() + 1) != state.outer + menu60::kAbsoluteSpan ||
            !menu60::JumpMatches(state.outerBridge.data() + menu60::kAbsoluteSpan, menu + lane.menuHandler))
            return false;

        const auto relay = RelayTarget(state.outerBridge.data());
        std::array<std::uint8_t, menu60::kAbsoluteSpan> innerRelay{};
        if (!relay || !region(Region::Bridge, 0, relay, innerRelay.size()) ||
            !read.Get(relay, innerRelay))
            return false;
        live.address = RelayTarget(innerRelay.data());
        if (!live.address || !region(Region::Code, angelsModule, live.address, N) ||
            !read.Get(live.address, live.code) || !handlerShape.Matches(live.code.data()))
            return false;

        // The verified handler calls or jumps through this RIP-relative native bridge slot.
        const auto slot = Relative(live.address + slotInstruction + 6,
                                   live.code.data() + slotInstruction + 2);
        return region(Region::Slot, angelsModule, slot, sizeof(state.inner)) &&
               read.Get(slot, state.inner) && state.inner != state.outer &&
               relay == state.inner + menu60::kRelayOffset &&
               region(Region::Bridge, 0, state.inner, state.nativeBridge.size()) &&
               read.Get(state.inner, state.nativeBridge) &&
               !std::memcmp(state.nativeBridge.data(), lane.stock.data(), lane.stock.size()) &&
               menu60::JumpMatches(state.nativeBridge.data() + lane.stock.size(), lane.entry + lane.stock.size()) &&
               menu60::JumpMatches(state.nativeBridge.data() + menu60::kRelayOffset, live.address);
    };

    LaneSample first{}, second{};
    HandlerSample<N> later{};
    return sample(first, handler) && sample(second, later) && first == second && handler == later;
}

struct FlightState {
    std::uint8_t wingedMotion{}, rocketEnabled{};
    std::uint64_t launchStart{}, rocketDeadline{};
    bool operator==(const FlightState&) const = default;
};

template<size_t N, size_t K>
size_t UniqueGate(std::span<const std::uint8_t> callback, const CodeShape<N, K>& shape) {
    size_t found = callback.size();
    for (size_t i = 0; i + N <= callback.size(); ++i) {
        if (!shape.Matches(callback.data() + i)) continue;
        if (found != callback.size()) return callback.size();
        found = i;
    }
    return found;
}

inline bool FlightIdle(const boss::Reader& read, CheckRegion region, uintptr_t module,
                       const HandlerSample<kStepper.bytes.size()>& stepper) {
    constexpr size_t invokeFlight = 0x28;
    const auto stepCallback = Relative(stepper.address + invokeFlight + 5, stepper.code.data() + invokeFlight + 1);
    // Only inspect a bounded region inside the verified handler's own executable image.
    std::array<std::uint8_t, 0x900> callback{};
    if (!region(Region::Code, module, stepCallback, callback.size()) ||
        !read.Get(stepCallback, callback)) return false;
    const auto motionOffset = UniqueGate(callback, kWingedMovementGate);
    const auto launchOffset = UniqueGate(callback, kLaunchGate);
    if (motionOffset >= launchOffset || launchOffset == callback.size()) return false;
    const auto* motion = callback.data() + motionOffset;
    const auto* launch = callback.data() + launchOffset;
    const auto motionAddress = stepCallback + motionOffset;
    const auto launchAddress = stepCallback + launchOffset;

    const auto motionExit = Relative(motionAddress + 33, motion + 29);
    const auto launchExit = Relative(launchAddress + 16, launch + 12);
    const auto local = [&](uintptr_t at) { return at >= stepCallback && at - stepCallback < callback.size(); };
    if (Relative(motionAddress + 7, motion + 3) != module ||
        !local(motionExit) || motionExit <= motionAddress + kWingedMovementGate.bytes.size() ||
        motionExit != Relative(motionAddress + 46, motion + 42) ||
        motionExit != Relative(motionAddress + 59, motion + 55) ||
        motionExit != Relative(motionAddress + 74, motion + 70) ||
        !local(launchExit) || launchExit <= launchAddress + kLaunchGate.bytes.size() ||
        launchExit != Relative(launchAddress + 29, launch + 25) ||
        launchExit != Relative(launchAddress + 42, launch + 38))
        return false;

    const auto flightBlock = Relative(motionAddress + 38, motion + 34);
    const auto rocketCheck = Relative(motionAddress + 51, motion + 47);
    std::array<std::uint8_t, kRocketGate.bytes.size()> rocket{};
    if (flightBlock != Relative(launchAddress + 21, launch + 17) ||
        !region(Region::Code, module, flightBlock, 1) ||
        rocketCheck != Relative(launchAddress + 34, launch + 30) ||
        !region(Region::Code, module, rocketCheck, rocket.size()) ||
        !read.Get(rocketCheck, rocket) || !kRocketGate.Matches(rocket.data())) return false;

    // The stepper separately tests this state before changing the velocity.
    // Outfit takeoff detection can be true during a regular aerial palm.
    std::uint32_t wingedOffset{};
    std::memcpy(&wingedOffset, motion + 0x3E, sizeof(wingedOffset));
    if (std::memcmp(motion + 10, motion + 0x3E, sizeof(wingedOffset)) != 0) return false;
    const auto wingedSlot = module + wingedOffset;
    const auto outfitCache = Relative(motionAddress + 24, motion + 20);
    if (wingedSlot == outfitCache || !region(Region::Slot, module, outfitCache, 1)) return false;
    const auto launchSlot = Relative(launchAddress + 7, launch + 3);
    const auto rocketSlot = Relative(rocketCheck + 11, rocket.data() + 6);
    const auto deadlineSlot = Relative(rocketCheck + 25, rocket.data() + 21);
    const auto state = [&](FlightState& snapshot) {
        return region(Region::Slot, module, wingedSlot, 1) && read.Get(wingedSlot, snapshot.wingedMotion) &&
               region(Region::Slot, module, launchSlot, 8) && read.Get(launchSlot, snapshot.launchStart) &&
               region(Region::Slot, module, rocketSlot, 1) && read.Get(rocketSlot, snapshot.rocketEnabled) &&
               region(Region::Slot, module, deadlineSlot, 8) && read.Get(deadlineSlot, snapshot.rocketDeadline);
    };
    FlightState first{}, second{};
    const auto now = GetTickCount64();
    return state(first) && state(second) && first == second && !first.wingedMotion && !first.launchStart &&
           first.rocketEnabled <= 1 && (!first.rocketEnabled || first.rocketDeadline <= now);
}

inline bool Verify(const boss::Reader& read, uintptr_t locomotion, uintptr_t stepper,
                   menu60::Provider owner, uintptr_t module, bool forBoost, CheckRegion region = WindowsRegion) {
    if (!owner || !module || module == owner.module) return false;

    const auto flagsReady = [&] {
        std::uint8_t locomotionReady{}, stepperReady{};
        return read.Get(owner.module + owner.profile->movementReady, locomotionReady) &&
               read.Get(owner.module + menu60::StepperReadySlot(*owner.profile), stepperReady) &&
               locomotionReady == 1 && stepperReady == 1;
    };
    const auto& p = *owner.profile;
    const Lane loc{locomotion, p.locomotionTarget, p.locomotionOriginal, p.locomotionHandler,
                   menu60::kLocomotionPrefix};
    const Lane step{stepper, p.stepperTarget, p.stepperOriginal, p.stepperHandler,
                    menu60::kStepperPrefix};
    HandlerSample<kLocomotion.bytes.size()> locHandler{};
    HandlerSample<kStepper.bytes.size()> stepHandler{};
    return flagsReady() &&
           MatchCode(read, region, owner.module, owner.module + loc.menuHandler, p.locomotionBytes) &&
           MatchCode(read, region, owner.module, owner.module + step.menuHandler, p.stepperBytes) &&
           VerifyLane(read, region, owner.module, module, loc, kLocomotion, 0x5C, locHandler) &&
           VerifyLane(read, region, owner.module, module, step, kStepper, 0x4F, stepHandler) &&
           flagsReady() && (!forBoost || FlightIdle(read, region, module, stepHandler));
}

struct TraversalView {
    boss::Reader raw;
    uintptr_t locomotion, stepper;
    menu60::Provider owner;
    uintptr_t module;
    CheckRegion region = WindowsRegion;

    static bool Read(void* opaque, uintptr_t at, void* out, size_t size) {
        const auto& view = *static_cast<TraversalView*>(opaque);
        if (!view.raw.Bytes(at, out, size)) return false;
        const auto& stock = menu60::kStepperPrefix;
        if (at != view.stepper || size < stock.size() || !std::memcmp(out, stock.data(), stock.size()))
            return true;
        std::array<std::uint8_t, stock.size()> entry{};
        if (!Verify(view.raw, view.locomotion, view.stepper, view.owner, view.module, false, view.region) ||
            !view.raw.Get(at, entry) || std::memcmp(out, entry.data(), entry.size()))
            return false;
        // Only the validation copy is normalized. Neither provider's hook is changed.
        std::memcpy(out, stock.data(), stock.size());
        return true;
    }
};

}  // namespace superjump::angels

