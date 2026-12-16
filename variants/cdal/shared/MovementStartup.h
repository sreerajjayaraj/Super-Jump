#pragma once
#include "ClassicMovement.h"
#include <algorithm>
#include <cstdint>

namespace superjump::classic {
enum class StartupStage { Provider, Locomotion, Traversal, Delta, Ready };
inline const char* StageName(StartupStage state) {
    switch (state) {
    case StartupStage::Provider: return "provider";
    case StartupStage::Locomotion: return "locomotion";
    case StartupStage::Traversal: return "traversal";
    case StartupStage::Delta: return "delta";
    case StartupStage::Ready: return "ready";
    }
    return "unknown";
}

// Only the startup worker waits. Probes never install hooks or cache a partial proof.
template<class Clock, class SleepFor, class Probe, class Report>
bool AwaitMovement(int waitMs, int pollMs, Clock now, SleepFor sleepFor, Probe probe, Report report) {
    const auto budget=static_cast<std::uint64_t>(std::clamp(waitMs,0,120000));
    const auto period=static_cast<std::uint64_t>(std::clamp(pollMs,25,1000));
    const auto start=now();
    StartupStage last=StartupStage::Provider;
    std::uint64_t nextReport=0;
    unsigned reports=0;
    for (;;) {
        const auto stage=probe();
        const auto elapsed=now()-start;
        const bool success=stage==StartupStage::Ready;
        const bool done=success || stage==StartupStage::Provider || elapsed>=budget;
        if (done || (reports<12 && (stage!=last || elapsed>=nextReport))) {
            report(stage,elapsed,budget,period,done);
            nextReport=elapsed+5000;
            ++reports;
        }
        if (done) return success;
        last=stage;
        sleepFor(static_cast<unsigned>((std::min)(period,budget-elapsed)));
    }
}

inline StartupStage MovementStage(const boss::Reader& reader,const boss::Profile& profile,
                                  menu60::Provider menu,uintptr_t angels,uintptr_t flyer) {
    if (menu.module && !menu) return StartupStage::Provider;
    if (!LocomotionReady(reader,profile,menu,menu60::PrivateExecutable,angels))
        return StartupStage::Locomotion;
    if (!TraversalReady(reader,profile,menu,menu60::PrivateExecutable,angels))
        return StartupStage::Traversal;
    if (!DeltaReady(reader,profile,menu,false,flyer))
        return StartupStage::Delta;
    return StartupStage::Ready;
}

// Read-only diagnostic observations. These values never authorize a boost.
struct StartupObservation {
    unsigned locomotion=2, stepper=2;
    bool targets=false, stockLocomotion=false, stockStepper=false;
};
inline StartupObservation ObserveStartup(const boss::Reader& r,uintptr_t base,menu60::Provider menu) {
    StartupObservation state;
    std::array<std::uint8_t,7> a{},b{};
    const auto loc=base+current_game::kLocomotion,step=base+current_game::kStepper;
    state.stockLocomotion=r.Get(loc,a) && a==menu60::kLocomotionPrefix;
    state.stockStepper=r.Get(step,b) && b==menu60::kStepperPrefix;
    if (menu) {
        std::uint8_t flag{};
        uintptr_t l{},s{};
        const auto& profile=*menu.profile;
        if (r.Get(menu.module+profile.movementReady,flag)) state.locomotion=flag;
        if (r.Get(menu.module+menu60::StepperReadySlot(profile),flag)) state.stepper=flag;
        state.targets=r.Get(menu.module+profile.locomotionTarget,l) && l==loc &&
                      r.Get(menu.module+profile.stepperTarget,s) && s==step;
    }
    return state;
}
} // namespace superjump::classic
