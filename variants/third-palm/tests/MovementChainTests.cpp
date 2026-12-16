#include "../src/LayoutValidation.h"
#include "Angels512Fixture.h"
#include "Angels515Fixture.h"

#include <array>
#include <cstring>
#include <iostream>
#include <vector>

using namespace superjump;

namespace {

using Address = std::uintptr_t;
constexpr Address game = 0x140000000, menu = 0x180000000, angelsBase = 0x190000000;
constexpr Address loc = game + current_game::kLocomotion;
constexpr Address step = game + current_game::kStepper;
constexpr Address outerLoc = game - 0x10000, outerStep = outerLoc + 0x40;
constexpr Address innerLoc = game - 0x20000, innerStep = innerLoc + 0x40;
constexpr Address originalLocSlot = angelsBase + 0x1E9278, originalStepSlot = angelsBase + 0x1E90A0;
constexpr Address angelLoc = angelsBase + 0x82EC0, angelStep = angelsBase + 0x2760;
constexpr Address dlLoc = menu + 0x1349F0, dlStep = menu + 0x1347A0;

struct Fixture {
    struct Bytes { Address address; std::vector<std::uint8_t> data; };
    std::vector<Bytes> ranges;
    menu60::Profile provider{};
    menu60::AdaptiveLayout adaptive{};

    void Put(Address at, const void* data, std::size_t count) {
        const auto* first = static_cast<const std::uint8_t*>(data);
        for (auto& range : ranges) if (range.address == at) {
            range.data.assign(first, first + count);
            return;
        }
        ranges.push_back({at, {first, first + count}});
    }

    template<typename T> void Put(Address at, const T& value) { Put(at, &value, sizeof(value)); }

    static bool Read(void* opaque, Address at, void* out, std::size_t count) {
        const auto& fixture = *static_cast<Fixture*>(opaque);
        for (const auto& [base, data] : fixture.ranges)
            if (at >= base && at - base < data.size() && count <= data.size() - (at - base)) {
                std::memcpy(out, data.data() + (at - base), count);
                return true;
            }
        return false;
    }

    static bool Region(angels::Region kind, Address owner, Address at, std::size_t size) {
        if (kind == angels::Region::Bridge)
            return size <= 64 && at >= innerLoc && at <= outerStep + 64;
        return (owner == menu || owner == angelsBase) && at >= owner && at - owner < 0x900000;
    }

    static void AbsJump(std::uint8_t* out, Address target) {
        std::memcpy(out, menu60::kAbsoluteJump.data(), 6);
        std::memcpy(out + 6, &target, 8);
    }

    void Chain(Address entry, const std::array<std::uint8_t,7>& stock,
               Address outer, Address inner, Address menuHandler, Address angelHandler,
               Address menuTarget, Address menuOriginal, Address angelOriginal) {
        auto patched = stock;
        patched[0] = 0xE9;
        const auto displacement = static_cast<std::int32_t>((outer + 14) - (entry + 5));
        std::memcpy(patched.data() + 1, &displacement, 4);
        Put(entry, patched);
        std::array<std::uint8_t,35> outerBridge{}, innerBridge{};
        AbsJump(outerBridge.data(), inner + 21);
        AbsJump(outerBridge.data() + 14, menuHandler);
        std::copy(stock.begin(), stock.end(), innerBridge.begin());
        AbsJump(innerBridge.data() + 7, entry + 7);
        AbsJump(innerBridge.data() + 21, angelHandler);
        Put(outer, outerBridge);
        Put(inner, innerBridge);
        Put(menu + menuTarget, entry);
        Put(menu + menuOriginal, outer);
        Put(angelOriginal, inner);
    }

    template<typename Motion, typename Launch>
    void PutCallback(Address callback, Address motionAddress, const Motion& motion,
                     Address launchAddress, const Launch& launch) {
        std::array<std::uint8_t, 0x900> code{};
        std::copy(motion.begin(), motion.end(), code.begin() + (motionAddress - callback));
        std::copy(launch.begin(), launch.end(), code.begin() + (launchAddress - callback));
        Put(callback, code);
    }

    Fixture() {
        provider.locomotionTarget = 0x84D1F8;
        provider.locomotionOriginal = 0x84D1E8;
        provider.locomotionHandler = dlLoc - menu;
        provider.stepperTarget = 0x84D200;
        provider.stepperOriginal = 0x84D1F0;
        provider.stepperHandler = dlStep - menu;
        provider.flightEnabled = 0x8494EC;
        provider.movementReady = 0x84D1C7;
        adaptive.stepperReady = 0x84D1D4;
        provider.adaptive = &adaptive;
        Put(menu + provider.movementReady, std::uint8_t{1});
        Put(menu + adaptive.stepperReady, std::uint8_t{1});
        Put(menu + provider.flightEnabled, std::array<std::uint32_t, 2>{1, 0});
        Put(game + current_game::kDelta, menu60::kStockDelta);
        Put(dlLoc, provider.locomotionBytes);
        Put(dlStep, provider.stepperBytes);
        Put(angelLoc, fixture512::kLocomotion);
        Put(angelStep, fixture512::kStepper);
        PutCallback(angelsBase + 0x82F90, angelsBase + 0x83371, fixture512::kWingedMovementGate,
                    angelsBase + 0x83706, fixture512::kLaunchGate);
        Put(angelsBase + 0x9DE60, fixture512::kRocketGate);
        Put(angelsBase + 0x1E9128, std::uint8_t{0});
        Put(angelsBase + 0x1E912D, std::uint8_t{0});
        Put(angelsBase + 0x1E92E8, std::uint64_t{0});
        Put(angelsBase + 0x1DED97, std::uint8_t{0});
        Put(angelsBase + 0x25B050, std::uint64_t{0});
        Chain(loc, menu60::kLocomotionPrefix, outerLoc, innerLoc, dlLoc, angelLoc,
              provider.locomotionTarget, provider.locomotionOriginal, originalLocSlot);
        Chain(step, menu60::kStepperPrefix, outerStep, innerStep, dlStep, angelStep,
              provider.stepperTarget, provider.stepperOriginal, originalStepSlot);
    }
};

}  // namespace

int main() {
    Fixture f;
    const boss::Reader read{&f, Fixture::Read};
    boss::Profile profile{};
    profile.base = game;
    profile.current_layout = true;
    const auto route = [&](bool forBoost = true, Address module = angelsBase) {
        return ResolveMovementPath(read, profile, {menu, &f.provider}, forBoost, 0, module, Fixture::Region);
    };
    unsigned failures{};
    const auto check = [&](bool pass, const char* name) {
        if (!pass) {
            std::cerr << name << '\n';
            ++failures;
        }
    };
    check(route() == MovementPath::SharedAngelsMovement, "Rejects the observed idle chain");
    check(route(true, 0) == MovementPath::Unavailable, "Accepts a chain without its module owner");
    angels::TraversalView view{read, loc, step, {menu, &f.provider}, angelsBase, Fixture::Region};
    const boss::Reader traversal{&view, angels::TraversalView::Read};
    std::array<std::uint8_t, 7> stepperView{};
    check(traversal.Get(step, stepperView) && stepperView == menu60::kStepperPrefix,
          "Rejects the verified stepper prefix during traversal validation");
    check(read.Get(step, stepperView) && stepperView[0] == 0xE9,
          "Did not preserve the real shared hook");

    f.Put(menu + f.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 1});
    check(route() == MovementPath::Unavailable, "Accepts engaged DLMM True Flight");
    check(route(false) == MovementPath::SharedAngelsMovement, "Cannot validate startup layout during flight");
    f.Put(menu + f.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 0});
    f.Put(angelsBase + 0x1E9128, std::uint8_t{1});
    check(route() == MovementPath::SharedAngelsMovement, "Flight outfit takeoff blocks an ordinary aerial palm");
    f.Put(angelsBase + 0x1E9128, std::uint8_t{0});
    f.Put(angelsBase + 0x1E912D, std::uint8_t{1});
    check(route() == MovementPath::Unavailable, "Accepts active Winged Kliff Flight without an outfit change");
    f.Put(angelsBase + 0x1E912D, std::uint8_t{0});
    f.Put(angelsBase + 0x1E92E8, std::uint64_t{1});
    check(route() == MovementPath::Unavailable, "Accepts active launch boost");
    f.Put(angelsBase + 0x1E92E8, std::uint64_t{0});
    f.Put(angelsBase + 0x1DED97, std::uint8_t{1});
    f.Put(angelsBase + 0x25B050, UINT64_MAX);
    check(route() == MovementPath::Unavailable, "Accepts active rocket launch");
    f.Put(angelsBase + 0x25B050, std::uint64_t{0});
    check(route() == MovementPath::SharedAngelsMovement, "Does not resume after flight");

    auto changedHandler = fixture512::kStepper;
    changedHandler[0] = 0x90;
    f.Put(angelStep, changedHandler);
    check(route() == MovementPath::Unavailable, "Accepts a changed Angels and Demons handler");
    f.Put(angelStep, fixture512::kStepper);
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{0});
    check(route() == MovementPath::Unavailable, "Accepts a stale DLMM readiness flag");
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{1});

    std::array<std::uint8_t, 35> changedReturn{};
    check(read.Get(innerStep, changedReturn), "Cannot read the test bridge");
    changedReturn[13] ^= 0x01;
    f.Put(innerStep, changedReturn);
    check(route() == MovementPath::Unavailable, "Accepts a changed native continuation");
    check(!traversal.Get(step, stepperView), "Normalizes the prefix with a changed native continuation");
    f.Put(loc, menu60::kLocomotionPrefix);
    f.Put(step, menu60::kStepperPrefix);
    f.Put(menu + f.provider.movementReady, std::uint8_t{0});
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{0});
    check(route() == MovementPath::VerifiedEntry, "Rejects the normal native path");

    Fixture updated;
    // This fixture maps one provider image at a time.
    updated.Put(angelsBase + 0x82F90, std::array<std::uint8_t, 0x900>{});
    const auto updatedLoc = angelsBase + fixture515::kLocomotionRva;
    const auto updatedStep = angelsBase + fixture515::kStepperRva;
    updated.Put(updatedLoc, fixture515::kLocomotion);
    updated.Put(updatedStep, fixture515::kStepper);
    const auto updatedCallback = angelsBase + 0x82E20;
    const auto motionGate = angelsBase + fixture515::kWingedMovementGateRva;
    const auto launchGate = angelsBase + fixture515::kLaunchGateRva;
    updated.PutCallback(updatedCallback, motionGate, fixture515::kWingedMovementGate,
                        launchGate, fixture515::kLaunchGate);
    updated.Put(angelsBase + fixture515::kRocketGateRva, fixture515::kRocketGate);
    updated.Chain(loc, menu60::kLocomotionPrefix, outerLoc, innerLoc, dlLoc, updatedLoc,
                  updated.provider.locomotionTarget, updated.provider.locomotionOriginal, originalLocSlot);
    const boss::Reader updatedRead{&updated, Fixture::Read};
    const menu60::Provider updatedMenu{menu, &updated.provider};
    const auto updatedRoute = [&](bool forBoost = true) {
        return ResolveMovementPath(updatedRead, profile, updatedMenu, forBoost, 0, angelsBase, Fixture::Region);
    };
    check(updatedRoute(false) == MovementPath::SharedAngelsMovement, "Rejects the 5.1.5 continuation");
    check(updatedRoute() == MovementPath::SharedAngelsMovement, "Rejects the idle 5.1.5 movement chain");
    angels::TraversalView updatedView{updatedRead, loc, step, updatedMenu, angelsBase, Fixture::Region};
    check(angels::TraversalView::Read(&updatedView, step, stepperView.data(), stepperView.size()) &&
              stepperView == menu60::kStepperPrefix, "Rejects traversal over the verified 5.1.5 stepper");
    updated.Put(angelsBase + 0x1E9128, std::uint8_t{1});
    check(updatedRoute() == MovementPath::SharedAngelsMovement, "The 5.1.5 outfit change blocks a passive jump");
    updated.Put(angelsBase + 0x1E912D, std::uint8_t{1});
    check(updatedRoute() == MovementPath::Unavailable, "Allows a boost during 5.1.5 powered flight");
    updated.Put(angelsBase + 0x1E912D, std::uint8_t{0});
    updated.Put(angelsBase + 0x1E92E8, std::uint64_t{1});
    check(updatedRoute() == MovementPath::Unavailable, "Allows a boost during the 5.1.5 flap launch");
    updated.Put(angelsBase + 0x1E92E8, std::uint64_t{0});
    updated.Put(angelsBase + 0x1DED97, std::uint8_t{1});
    updated.Put(angelsBase + 0x25B050, UINT64_MAX);
    check(updatedRoute() == MovementPath::Unavailable, "Allows a boost during the 5.1.5 rocket launch");
    updated.Put(angelsBase + 0x25B050, std::uint64_t{0});
    updated.Put(menu + updated.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 1});
    check(updatedRoute() == MovementPath::Unavailable, "The 5.1.5 chain ignores powered DLMM flight");
    updated.Put(menu + updated.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 0});
    check(updatedRoute() == MovementPath::SharedAngelsMovement, "The 5.1.5 chain stays blocked after flight stops");

    // Move the gate within its function and adjust its relative operands, as a
    // compiler can do after adding independent code before the gate.
    auto moved = fixture515::kWingedMovementGate;
    constexpr std::int32_t shift = 0x100;
    for (const auto at : {3, 20, 29, 34, 42, 47, 55, 70}) {
        std::int32_t relative{};
        std::memcpy(&relative, moved.data() + at, sizeof(relative));
        relative += shift;
        std::memcpy(moved.data() + at, &relative, sizeof(relative));
    }
    updated.PutCallback(updatedCallback, motionGate - shift, moved, launchGate, fixture515::kLaunchGate);
    check(updatedRoute() == MovementPath::SharedAngelsMovement, "Depends on the gate's offset within the provider");
    moved[62] ^= 1;
    updated.PutCallback(updatedCallback, motionGate - shift, moved, launchGate, fixture515::kLaunchGate);
    check(updatedRoute() == MovementPath::Unavailable, "Accepts inconsistent reads of the powered-flight flag");
    updated.Put(updatedStep, fixture512::kStepper);
    // The wrapper no longer calls the verified current movement function.
    check(updatedRoute() == MovementPath::Unavailable, "Accepts an unrelated-flight callback");
    return failures ? 1 : 0;
}

