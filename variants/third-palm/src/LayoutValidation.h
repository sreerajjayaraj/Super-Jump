#pragma once

#include <PalmMenuModeContract.h>
#include "AngelsMovementContract.h"
#include "FreedomFlyerContract.h"
#include "SuperGlideContract.h"
#include <PalmNativeContracts.h>
#include <SuperJumpTraversalNativeProfile.h>
#include <AxiomDelayContract.h>
#include <native-trace/TraceVerificationDiagnostics.h>
#include <CurrentPalmLayout.generated.h>

namespace superjump {

enum class LayoutResult { Valid, MovementMismatch, TraversalMismatch, PalmMismatch };
enum class MovementPath { Unavailable, VerifiedEntry, NativeContinuation, SharedAngelsMovement };

inline uintptr_t StepperRva(const boss::Profile& profile) {
    return profile.current_layout ? current_game::kStepper : menu60::ShiftedStepper(profile.shifted_layout);
}

inline bool VerifyCurrentPalm(const boss::Reader& reader, uintptr_t base,
                              palm::menu_mode::Provider provider) {
    palm::menu_mode::View mode(reader, base, provider, motiontrace::runtime::PrivateExecutable,
                              nullptr, current_game::kModeSwitch);
    return current_game::MatchBlocks(mode.Wrapped(), base, current_game::kPalmBlocks);
}

inline MovementPath ResolveMovementPath(const boss::Reader& reader, const boss::Profile& profile,
                                        menu60::Provider owner, bool forBoost, uintptr_t flyer = 0,
                                        uintptr_t angelsModule = 0,
                                        angels::CheckRegion region = angels::WindowsRegion) {
    const auto base = profile.base;
    const auto shifted = profile.shifted_layout;
    if (forBoost && !menu60::FlightAllowsBoost(reader, owner)) return MovementPath::Unavailable;
    const auto delta = base + (profile.current_layout ? current_game::kDelta :
                              shifted ? 0x4607B2F : menu60::kDeltaRva);
    freedom_flyer::View movement{reader,delta,{}};
    if (flyer) {
        movement.proof = freedom_flyer::Verify(reader,base,delta,flyer,forBoost,menu60::FlightCaveRegion);
        if (!movement.proof.verified) return MovementPath::Unavailable;
    }
    if (!menu60::DeltaReadyAt(movement.Reader(), base, delta, owner, forBoost) ||
        (flyer && forBoost && !freedom_flyer::Neutral(reader, flyer)))
        return MovementPath::Unavailable;
    if (profile.current_layout) {
        const auto locomotion = base + current_game::kLocomotion;
        const auto stepper = base + StepperRva(profile);
        if (menu60::LocomotionReadyAt(reader, locomotion, stepper, owner))
            return MovementPath::VerifiedEntry;
        if (angels::Verify(reader, locomotion, stepper, owner, angelsModule, forBoost, region))
            return MovementPath::SharedAngelsMovement;
        return MovementPath::Unavailable;
    }
    if (menu60::LocomotionReady(reader, base, owner, menu60::PrivateExecutable, shifted))
        return MovementPath::VerifiedEntry;

    // No chain into an unknown entry hook. The independent observation point
    // is downstream of it. Require untouched stepper and writer semantics;
    // the callback still proves actor/body ownership when the frame arrives.
    if (owner.module) return MovementPath::Unavailable;
    std::array<std::uint8_t, menu60::kStepperPrefix.size()> first{}, second{};
    const auto stepper = base + menu60::ShiftedStepper(shifted);
    if (!reader.Get(stepper, first) || first != menu60::kStepperPrefix ||
        !reader.Get(stepper, second) || second != first) return MovementPath::Unavailable;
    return MovementPath::NativeContinuation;
}

inline LayoutResult ValidateGameLayout(const boss::Reader& reader, const boss::Profile& profile,
                                      palm::menu_mode::Provider provider,
                                      std::span<const std::uint32_t> callers,
                                      uintptr_t flyer = 0, uintptr_t glide = 0, uintptr_t angelsModule = 0) {
    const auto base = profile.base;
    const auto shifted = profile.shifted_layout;
    const auto owner = provider.Movement();
    super_glide::View flight{reader,base+StepperRva(profile),glide};
    if (glide) flight.Prepare(false);
    const auto movement = flight.Reader();
    const auto path = ResolveMovementPath(movement, profile, owner, false, flyer, angelsModule);
    if (path == MovementPath::Unavailable)
        return LayoutResult::MovementMismatch;
    menu60::TraversalView traversalView{movement, movement, base + StepperRva(profile), owner};
    angels::TraversalView sharedView{movement, base + current_game::kLocomotion,
                                     base + StepperRva(profile), owner, angelsModule};
    const auto traversalReader = path == MovementPath::SharedAngelsMovement
        ? boss::Reader{&sharedView, angels::TraversalView::Read}
        : boss::Reader{&traversalView, menu60::TraversalView::Read};
    const bool traversalReady = profile.current_layout ? current_game::VerifyTraversal(traversalReader, base) :
        traversal::native::Validate(traversalReader, base, shifted);
    if (!traversalReady)
        return LayoutResult::TraversalMismatch;
    if (profile.current_layout)
        return VerifyCurrentPalm(reader, base, provider) ? LayoutResult::Valid : LayoutResult::PalmMismatch;

    palm::menu_mode::View mode(reader, base, provider, motiontrace::runtime::PrivateExecutable,
        nullptr, shifted ? palm::menu_mode::kShiftedModeRva : palm::menu_mode::kModeRva);
    traversal::native::AxiomDelayView axiom{mode.Wrapped(), base, shifted};
    const auto normalized = axiom.Wrapped();
    motiontrace::diagnostics::Failure failure{};
    const auto extra = shifted ? std::span<const motiontrace::ContractBlock>{palm::native::shifted::kExtraContracts} :
        std::span<const motiontrace::ContractBlock>{palm::native::kExtraContracts};
    return motiontrace::diagnostics::Contracts(normalized, base, 0, {}, failure, shifted, callers) &&
           motiontrace::CheckContracts(normalized, base, extra, {}) ?
        LayoutResult::Valid : LayoutResult::PalmMismatch;
}

} // namespace superjump
