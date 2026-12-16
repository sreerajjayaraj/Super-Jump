#pragma once

#include <PalmMenuModeContract.h>
#include "AngelsMovementContract.h"
#include "FreedomFlyerContract.h"
#include "SuperGlideContract.h"
#include "SuperJumpTraversalGuard.h"
#include <CurrentPalmLayout.generated.h>

namespace superjump {

enum class LayoutResult { Valid, MovementMismatch, TraversalMismatch, PalmMismatch };
enum class MovementPath { Unavailable, VerifiedEntry, NativeContinuation, SharedAngelsMovement };

inline uintptr_t StepperRva(const boss::Profile& profile) {
    return current_game::kStepper;
}

inline bool VerifyCurrentPalm(const boss::Reader& reader, uintptr_t base,
                              palm::menu_mode::Provider provider) {
    palm::menu_mode::View mode(reader, base, provider, motiontrace::runtime::PrivateExecutable,
                              nullptr, current_game::kModeSwitch);
    return current_game::VerifyPalm(mode.Wrapped(), base);
}

inline MovementPath ResolveMovementPath(const boss::Reader& reader, const boss::Profile& profile,
                                        menu60::Provider owner, bool forBoost, uintptr_t flyer = 0,
                                        uintptr_t angelsModule = 0,
                                        angels::CheckRegion region = angels::WindowsRegion) {
    const auto base = profile.base;
    if (forBoost && !menu60::FlightAllowsBoost(reader, owner)) return MovementPath::Unavailable;
    const auto delta = base + current_game::kDelta;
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
    return MovementPath::Unavailable;
}

inline LayoutResult ValidateGameLayout(const boss::Reader& reader, const boss::Profile& profile,
                                      palm::menu_mode::Provider provider,
                                      std::span<const std::uint32_t> callers,
                                      uintptr_t flyer = 0, uintptr_t glide = 0, uintptr_t angelsModule = 0) {
    const auto base = profile.base;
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
    if (!profile.current_layout || !current_game::VerifyTraversal(traversalReader, base))
        return LayoutResult::TraversalMismatch;
    return VerifyCurrentPalm(reader, base, provider) ? LayoutResult::Valid : LayoutResult::PalmMismatch;
}
}
