#ifdef NDEBUG
#undef NDEBUG
#endif
#include "SuperGlideContract.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <source_location>

namespace sg = superjump::super_glide;
namespace menu60 = superjump::menu60;
namespace boss = superjump::boss;
namespace {
constexpr uintptr_t stepper = 0x1439f78e0, module = 0x776f0000;
constexpr uintptr_t outer = 0x13fe00e0e, forward = 0x13fe00dc0;
constexpr uintptr_t menuRelay = 0x13ff40a55, state = 0x21000000;
constexpr uintptr_t game = 0x140000000, locomotion = game + 0x4606d60;
constexpr uintptr_t menu = 0x7ff967e60000;
constexpr uintptr_t menuOriginal = menuRelay-menu60::kRelayOffset, menuLocomotion = 0x13ff40080;

void Check(bool valid, const std::source_location& at = std::source_location::current()) {
    if (valid) return;
    std::fprintf(stderr,"SuperGlide fixture failed at line %u\n",at.line());
    std::exit(1);
}

struct Fixture {
    std::map<uintptr_t, uint8_t> bytes;
    unsigned stateReads = 0;
    bool transition = false;
    static bool Read(void* ptr, uintptr_t at, void* output, size_t length) {
        auto& fixture = *static_cast<Fixture*>(ptr);
        auto* result = static_cast<uint8_t*>(output);
        for (size_t i = 0; i < length; ++i) {
            const auto it = fixture.bytes.find(at + i);
            if (it == fixture.bytes.end()) return false;
            result[i] = it->second;
        }
        if (at == state + sg::kPoweredFlag && fixture.transition && ++fixture.stateReads == 2)
            result[0] = 1;
        return true;
    }
    static bool Region(sg::Region kind, uintptr_t, uintptr_t at, size_t) {
        switch (kind) {
        case sg::Region::Code: return at >= module + 0x1000 && at < module + 0x1030a6;
        case sg::Region::ImageSlot: return at >= module + 0x158000 && at < module + 0x190000;
        case sg::Region::Relay:
            return at == outer || (at >= forward && at < forward+32);
        case sg::Region::State: return at == state + sg::kPoweredFlag;
        }
        return false;
    }
    template<class T>
    void Put(uintptr_t at, const T& value) {
        const auto* data = reinterpret_cast<const uint8_t*>(&value);
        for (size_t i = 0; i < sizeof(T); ++i) bytes[at+i] = data[i];
    }
    void AbsoluteJump(uintptr_t at, uintptr_t to) {
        Put(at, menu60::kAbsoluteJump);
        Put(at + menu60::kAbsoluteJump.size(), to);
    }
    void MenuHook(uintptr_t entry, const sg::Entry& prefix, uintptr_t trampoline, uintptr_t handler) {
        Put(trampoline,prefix);
        AbsoluteJump(trampoline+prefix.size(),entry+prefix.size());
        AbsoluteJump(trampoline+menu60::kRelayOffset,handler);
        if (entry==stepper) return; // SuperGlide still holds the outer jump.
        Put(entry,prefix);
        Put(entry,uint8_t{0xe9});
        const auto displacement=static_cast<int64_t>(trampoline+menu60::kRelayOffset)
                                -static_cast<int64_t>(entry+menu60::kRelJump);
        Put(entry+1,static_cast<int32_t>(displacement));
    }
    menu60::Provider InstallMenu() {
        const auto& profile=menu60::kMenu604;
        Put(menu+profile.stepperTarget,stepper);
        Put(menu+profile.stepperOriginal,menuOriginal);
        Put(menu+profile.locomotionTarget,locomotion);
        Put(menu+profile.locomotionOriginal,menuLocomotion);
        Put(menu+profile.movementReady,std::array<uint8_t,2>{1,1});
        Put(menu+profile.flightEnabled,std::array<uint32_t,2>{0,0});
        MenuHook(stepper,menu60::kStepperPrefix,menuOriginal,menu+profile.stepperHandler);
        MenuHook(locomotion,menu60::kLocomotionPrefix,menuLocomotion,menu+profile.locomotionHandler);
        return {menu,&profile};
    }
    static bool MenuBridge(void*, uintptr_t at, size_t size) {
        return (at==menuOriginal || at==menuLocomotion) && size==sizeof(menu60::StepperBridge);
    }
    Fixture() {
        Put(stepper, menu60::kStepperPrefix);
        Put(stepper, uint8_t{0xe9});
        Put(stepper + 1, static_cast<int32_t>(static_cast<int64_t>(outer)-static_cast<int64_t>(stepper+5)));
        AbsoluteJump(outer, module + sg::kWrapperRva);
        AbsoluteJump(forward, menuRelay);
        Put(module + sg::kForwardSlot, forward);
        Put(module + sg::kFlightSlot, state);
        Put(state + sg::kPoweredFlag, uint8_t{0});
        Put(module + sg::kWrapperRva, sg::kWrapper);
        Put(module + sg::kFlightReadRva, sg::kFlightRead);
        Put(module + sg::kAdvanceRva, sg::kAdvance);
        Put(module + sg::kActivateRva, sg::kActivate);
        Put(module + sg::kDeactivateRva, sg::kDeactivate);
        Put(module + sg::kPublishStateRva, sg::kPublishState);
    }
    boss::Reader Reader() { return {this, Read}; }
    sg::View View() { return {Reader(), stepper, module, Region}; }
};
}

int main() {
    Fixture sample;
    const auto dlmm = sample.InstallMenu();
    auto view = sample.View();
    Check(view.Prepare(true));
    Check(menu60::LocomotionReadyAt(view.Reader(),locomotion,stepper,dlmm,Fixture::MenuBridge));
    Check(menu60::FlightAllowsBoost(view.Reader(),dlmm));
    sample.Put(menu+dlmm.profile->flightEnabled,std::array<uint32_t,2>{1,1});
    Check(!menu60::FlightAllowsBoost(view.Reader(),dlmm));
    sample.Put(menu+dlmm.profile->flightEnabled,std::array<uint32_t,2>{0,0});
    std::array<uint8_t,7> underlying{};
    Check(view.Reader().Get(stepper,underlying) && underlying[0]==0xe9);
    int32_t relative{};
    std::memcpy(&relative,underlying.data()+1,sizeof(relative));
    Check(static_cast<int64_t>(stepper+5)+relative==static_cast<int64_t>(menuRelay));
    sample.AbsoluteJump(menuRelay,menu+dlmm.profile->stepperHandler+1);
    Check(!menu60::LocomotionReadyAt(view.Reader(),locomotion,stepper,dlmm,Fixture::MenuBridge));
    sample.AbsoluteJump(menuRelay,menu+dlmm.profile->stepperHandler);
    sample.Put(state + sg::kPoweredFlag, uint8_t{1});
    Check(view.Prepare(false));
    Check(!view.Prepare(true));
    sample.Put(state + sg::kPoweredFlag, uint8_t{0});
    Check(view.Prepare(true));
    sample.transition = true;
    Check(!view.Prepare(true));
    sample.transition = false;

    // The verifier must use the current live entry, even after proof succeeded.
    Check(view.Prepare(true));
    sample.Put(stepper + 1, int32_t{0});
    Check(!view.Reader().Get(stepper,underlying));
    Check(!view.Prepare(true));

    Fixture brokenOwner;
    brokenOwner.AbsoluteJump(outer,module+sg::kWrapperRva+1);
    Check(!brokenOwner.View().Prepare(true));
    Fixture unknownState;
    unknownState.Put(module+sg::kFlightSlot,uintptr_t{0});
    Check(!unknownState.View().Prepare(true));
    Fixture wrongStateContract;
    wrongStateContract.Put(module+sg::kActivateRva,uint8_t{0x90});
    Check(!wrongStateContract.View().Prepare(true));
    Fixture looping;
    looping.AbsoluteJump(forward,stepper);
    Check(!looping.View().Prepare(true));

    Fixture stock;
    stock.Put(forward,menu60::kStepperPrefix);
    stock.AbsoluteJump(forward+menu60::kStepperPrefix.size(),stepper+menu60::kStepperPrefix.size());
    auto standalone = stock.View();
    Check(standalone.Prepare(true) && standalone.Reader().Get(stepper,underlying) &&
          underlying==menu60::kStepperPrefix);
}
