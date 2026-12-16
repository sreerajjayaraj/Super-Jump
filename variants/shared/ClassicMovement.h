#pragma once
#include "CurrentGameplayLayout.h"
#include "FreedomFlyerContract.h"
#include "MenuFlight.h"
#include "AngelsMovementContract.h"

namespace superjump::classic {
inline uintptr_t AngelsAndDemonsModule() {
    return reinterpret_cast<uintptr_t>(GetModuleHandleW(L"AngelsAndDemonsMenu.asi"));
}

inline bool LocomotionReady(const boss::Reader& reader,const boss::Profile& profile,menu60::Provider menu,
                            freedom_flyer::Executable executable=menu60::PrivateExecutable,
                            uintptr_t angelsModule=0,bool forBoost=false,
                            angels::CheckRegion region=angels::WindowsRegion) {
    const auto locomotion=profile.current_layout?current_game::kLocomotion:menu60::kLocomotion;
    const auto stepper=profile.current_layout?current_game::kStepper:menu60::kStepper;
    const auto entry=profile.base+locomotion, contact=profile.base+stepper;
    if (menu60::LocomotionReadyAt(reader,entry,contact,menu,executable)) return true;
    return profile.current_layout && angels::Verify(reader,entry,contact,menu,angelsModule,forBoost,region);
}

inline bool DeltaReady(const boss::Reader& reader,const boss::Profile& profile,menu60::Provider menu,
                       bool forBoost,uintptr_t flyer=0,
                       freedom_flyer::Executable executable=menu60::FlightCaveRegion) {
    if (!profile.current_layout) return !flyer && menu60::DeltaReady(reader,profile.base,menu,forBoost);
    if (flyer==UINTPTR_MAX) return false;
    const auto site=profile.base+current_game::kDelta;
    if (!flyer) return menu60::DeltaReadyAt(reader,profile.base,site,menu,forBoost,executable);
    const auto proof=freedom_flyer::Verify(reader,profile.base,site,flyer,forBoost,executable);
    if (!proof.verified) return false;
    freedom_flyer::View view{reader,site,proof};
    return menu60::DeltaReadyAt(view.Reader(),profile.base,site,menu,forBoost,executable) &&
           (!forBoost || freedom_flyer::Neutral(reader,flyer));
}

inline bool TraversalReady(const boss::Reader& reader,const boss::Profile& profile,menu60::Provider menu,
                           freedom_flyer::Executable executable=menu60::PrivateExecutable,
                           uintptr_t angelsModule=0,angels::CheckRegion region=angels::WindowsRegion) {
    const auto stepper=profile.current_layout?current_game::kStepper:menu60::kStepper;
    menu60::TraversalView view{reader,reader,profile.base+stepper,menu,executable};
    const boss::Reader verified{&view,menu60::TraversalView::Read};
    if (!profile.current_layout) return traversal::native::Validate(verified,profile.base);
    if (current_game::VerifyTraversal(verified,profile.base)) return true;
    if (!angelsModule) return false;
    angels::TraversalView shared{reader,profile.base+current_game::kLocomotion,profile.base+stepper,
                                 menu,angelsModule,region};
    const boss::Reader sharedReader{&shared,angels::TraversalView::Read};
    return current_game::VerifyTraversal(sharedReader,profile.base);
}

inline bool BoostMovementReady(const boss::Reader& reader,const boss::Profile& profile,
                               menu60::Provider menu,uintptr_t flyer) {
    return LocomotionReady(reader,profile,menu,menu60::PrivateExecutable,AngelsAndDemonsModule(),true) &&
           DeltaReady(reader,profile,menu,true,flyer);
}
} // namespace superjump::classic
