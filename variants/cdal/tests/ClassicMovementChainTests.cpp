#ifdef NDEBUG
#undef NDEBUG
#endif
#include "SuperJumpBossGuard.h"
#include "SuperJumpTraversalGuard.h"
#include "../shared/MovementStartup.h"
#include "Angels512Fixture.h"

#include <array>
#include <cstring>
#include <iostream>
#include <vector>

using namespace superjump;

namespace {

using Address = std::uintptr_t;
// Keep the simulated menu distinct from the provider's preferred base (0x180000000).
constexpr Address game = 0x140000000, menu = 0x170000000, angelsBase = 0x190000000;
constexpr Address loc = game + 0x100000;
constexpr Address step = game + 0x200000;
constexpr Address outerLoc = game - 0x10000, outerStep = outerLoc + 0x40;
constexpr Address innerLoc = game - 0x20000, innerStep = innerLoc + 0x40;
constexpr Address originalLocSlot = angelsBase + 0x1E9278, originalStepSlot = angelsBase + 0x1E90A0;
constexpr Address angelLoc = angelsBase + 0x82EC0, angelStep = angelsBase + 0x2760;
constexpr Address dlLoc = menu + 0x1349F0, dlStep = menu + 0x1347A0;

bool MappedRegion(angels::Region kind, Address owner, Address at, std::size_t size);

struct Fixture {
    struct Bytes { Address address; std::vector<std::uint8_t> data; };
    std::vector<Bytes> ranges;
    const std::uint8_t* providerImage{};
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
        // Unpublished or incorrect state slots must not read as idle from
        // the file's zero-filled data. Only instruction reads use the image.
        const auto base = reinterpret_cast<Address>(fixture.providerImage);
        if (!base || !MappedRegion(angels::Region::Code, base, at, count)) return false;
        __try {
            std::memcpy(out, reinterpret_cast<const void*>(at), count);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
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

    explicit Fixture(const std::uint8_t* image = nullptr) : providerImage(image) {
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
        if (image) return;  // Never overlay synthetic handlers on a mapped provider.
        Put(angelLoc, fixture512::kLocomotion);
        Put(angelStep, fixture512::kStepper);
        constexpr Address stepCallback = angelsBase + 0x82F90;
        std::array<std::uint8_t, 0x900> callback{};
        std::copy(fixture512::kWingedMovementGate.begin(), fixture512::kWingedMovementGate.end(),
                  callback.begin() + (0x83371 - 0x82F90));
        std::copy(fixture512::kLaunchGate.begin(), fixture512::kLaunchGate.end(),
                  callback.begin() + (0x83706 - 0x82F90));
        Put(stepCallback, callback);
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

// SEC_IMAGE_NO_EXECUTE does not reproduce loader page protections. Check
// the declared section permissions for every mapped code and data span.
bool MappedRegion(angels::Region kind, Address owner, Address at, std::size_t size) {
    if (owner == menu || kind == angels::Region::Bridge)
        return Fixture::Region(kind, owner, at, size);
    if (!owner || at < owner || !size) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(owner);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(owner + dos->e_lfanew);
    const auto rva = at - owner;
    const auto limit = nt->OptionalHeader.SizeOfImage;
    if (rva >= limit || size > limit - rva) return false;
    const auto* sections = IMAGE_FIRST_SECTION(nt);
    constexpr auto rx = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_EXECUTE;
    constexpr auto rw = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const auto& s = sections[i];
        if (rva < s.VirtualAddress) continue;
        const auto offset = rva - s.VirtualAddress;
        if (offset < s.Misc.VirtualSize && size <= s.Misc.VirtualSize - offset)
            return (s.Characteristics & (rx | rw)) == (kind == angels::Region::Code ? rx : rw);
    }
    return false;
}

// These RVAs describe the simulated detours and writable state only.
// The production verifier must recover the same slots from the mapped code.
struct AngelsLayout {
    const char* version;
    Address locomotion, stepper, originalLoc, originalStep;
    Address outfit, powered, launch, rocket, deadline;
};

constexpr AngelsLayout installedLayouts[] {
    {"5.1.9",  0x84AD0, 0x2760, 0x1EF698, 0x1EF4C0, 0x1EFD8C, 0x1EF54D, 0x1EF708, 0x1E4E06, 0x261470},
    {"5.1.12", 0x84C50, 0x2760, 0x1F2698, 0x1F24C0, 0x1F2D8C, 0x1F254D, 0x1F2708, 0x1E7E07, 0x264470}
};

bool CheckMappedChain(const std::uint8_t* image, const boss::Profile& profile) {
    const auto base = reinterpret_cast<Address>(image);
    if (base == menu) return false;
    const AngelsLayout* match = nullptr;
    for (const auto& layout : installedLayouts) {
        Fixture f(image);
        f.Chain(loc, menu60::kLocomotionPrefix, outerLoc, innerLoc, dlLoc, base + layout.locomotion,
                f.provider.locomotionTarget, f.provider.locomotionOriginal, base + layout.originalLoc);
        f.Chain(step, menu60::kStepperPrefix, outerStep, innerStep, dlStep, base + layout.stepper,
                f.provider.stepperTarget, f.provider.stepperOriginal, base + layout.originalStep);
        const boss::Reader read{&f, Fixture::Read};
        const menu60::Provider provider{menu, &f.provider};
        const auto allows = [&](bool forBoost = true) {
            return classic::LocomotionReady(read, profile, provider, menu60::PrivateExecutable,
                                            base, forBoost, MappedRegion);
        };
        if (!allows(false)) continue;
        if (match) return false;
        match = &layout;
        const auto failed = [&](const char* check) {
            std::cerr << "Angels and Demons " << layout.version << " failed " << check << '\n';
            return false;
        };
        if (allows()) return failed("missing flight state refusal");
        angels::TraversalView view{read, loc, step, provider, base, MappedRegion};
        std::array<std::uint8_t, 7> prefix{};
        if (!angels::TraversalView::Read(&view, step, prefix.data(), prefix.size()) ||
            prefix != menu60::kStepperPrefix || !read.Get(step, prefix) || prefix[0] != 0xE9)
            return failed("read-only traversal validation");

        f.Put(base + layout.outfit, std::uint8_t{1});
        f.Put(base + layout.powered, std::uint8_t{0});
        f.Put(base + layout.launch, std::uint64_t{0});
        f.Put(base + layout.rocket, std::uint8_t{0});
        f.Put(base + layout.deadline, std::uint64_t{0});
        if (!allows()) return failed("outfit-only idle movement");
        f.Put(base + layout.powered, std::uint8_t{1});
        if (allows() || !allows(false)) return failed("powered flight suppression");
        f.Put(base + layout.powered, std::uint8_t{0});
        if (!allows()) return failed("powered flight recovery");
        f.Put(base + layout.launch, std::uint64_t{1});
        if (allows()) return failed("launch suppression");
        f.Put(base + layout.launch, std::uint64_t{0});
        if (!allows()) return failed("launch recovery");
        f.Put(base + layout.rocket, std::uint8_t{1});
        f.Put(base + layout.deadline, UINT64_MAX);
        if (allows()) return failed("rocket suppression");
        f.Put(base + layout.deadline, std::uint64_t{0});
        if (!allows()) return failed("rocket expiry");
        f.Put(base + layout.rocket, std::uint8_t{2});
        if (allows()) return failed("invalid rocket flag refusal");

        // A crossed original must invalidate both startup and traversal.
        f.Put(base + layout.originalStep, innerLoc);
        if (allows(false) || angels::TraversalView::Read(&view, step, prefix.data(), prefix.size()))
            return failed("crossed continuation refusal");
    }
    if (!match) {
        std::cerr << "No verified Angels and Demons handler and original-slot pair\n";
        return false;
    }
    std::cout << "Verified mapped Angels and Demons " << match->version
              << " layout, flight suppression and continuation refusal\n";
    return true;
}

bool VerifyDeployedAngels(const wchar_t* fileName, const boss::Profile& profile) {
    const auto file = CreateFileW(fileName, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const auto mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    const auto* image = static_cast<const std::uint8_t*>(mapping ? MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0) : nullptr);
    bool compatible = false;
    if (image) {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
        if (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew >= 64 && dos->e_lfanew < 0x1000) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
            const auto sectionEnd = dos->e_lfanew + sizeof(IMAGE_NT_HEADERS64) +
                                    nt->FileHeader.NumberOfSections * sizeof(IMAGE_SECTION_HEADER);
            if (nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                nt->FileHeader.SizeOfOptionalHeader == sizeof(IMAGE_OPTIONAL_HEADER64) &&
                nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
                sectionEnd <= nt->OptionalHeader.SizeOfHeaders &&
                nt->OptionalHeader.SizeOfHeaders <= nt->OptionalHeader.SizeOfImage)
                compatible = CheckMappedChain(image, profile);
        }
        UnmapViewOfFile(image);
    }
    if (mapping) CloseHandle(mapping);
    CloseHandle(file);
    return compatible;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    current_game::kStepper=step-game; current_game::kLocomotion=loc-game; current_game::kDelta=0x300000;
    Fixture f;
    const boss::Reader read{&f, Fixture::Read};
    boss::Profile profile{};
    profile.base = game;
    profile.current_layout = true;
    const auto route = [&](bool forBoost = true, Address module = angelsBase) {
        const menu60::Provider provider{menu, &f.provider};
        return (!forBoost || menu60::FlightAllowsBoost(read, provider)) &&
               classic::LocomotionReady(read, profile, provider, menu60::PrivateExecutable,
                                        module, forBoost, Fixture::Region) &&
               classic::DeltaReady(read, profile, provider, forBoost);
    };
    unsigned failures{};
    const auto check = [&](bool pass, const char* name) {
        if (!pass) {
            std::cerr << name << '\n';
            ++failures;
        }
    };
    check(route(), "Rejects the observed idle chain");
    // Recreate a provider which publishes the two slots in different ticks.
    // Use the actual chain validator, with a virtual clock rather than wall time.
    auto startup = [&](int budget,int interval,std::uint64_t publishAt,bool wrongTarget) {
        std::uint64_t tick=0;
        unsigned probes=0,reports=0;
        bool final=false;
        const auto probe=[&]() {
            ++probes;
            f.Put(menu+f.provider.movementReady,std::uint8_t(tick>=publishAt/2));
            f.Put(menu+f.adaptive.stepperReady,std::uint8_t(tick>=publishAt));
            f.Put(menu+f.provider.stepperTarget,wrongTarget?step+1:step);
            return route(false)?classic::StartupStage::Ready:classic::StartupStage::Locomotion;
        };
        const bool ok=classic::AwaitMovement(budget,interval,[&]{return tick;},
            [&](unsigned ms){tick+=ms;},probe,
            [&](auto,auto,auto,auto,bool done){++reports;final=done;});
        check(reports>=1 && reports<=13 && final,"Missing or unbounded startup diagnostics");
        check(probes<=4801,"Unbounded startup polling");
        return std::pair{ok,tick};
    };
    check(startup(15000,100,22000,false)==std::pair{false,std::uint64_t{15000}},"Late provider passed the former deadline");
    check(startup(45000,100,22000,false)==std::pair{true,std::uint64_t{22000}},"Late provider did not recover");
    check(startup(45000,100,0,false)==std::pair{true,std::uint64_t{0}},"Ready provider was delayed");
    check(startup(45000,100,22000,true)==std::pair{false,std::uint64_t{45000}},"Accepted mismatched target");
    check(startup(451,100,451,false)==std::pair{true,std::uint64_t{451}},"Missed final bounded probe");
    check(startup(45000,100,46000,false)==std::pair{false,std::uint64_t{45000}},"Accepted one ready lane");
    check(startup(0,0,1,false)==std::pair{false,std::uint64_t{0}},"Zero wait did not fail closed");
    check(startup(999999,0,999999,false)==std::pair{false,std::uint64_t{120000}},"Missing maximum wait");
    check(startup(45000,100,0,false).first,"Could not restore valid chain");
    const auto observation=classic::ObserveStartup(read,game,{menu,&f.provider});
    check(observation.locomotion==1 && observation.stepper==1 && observation.targets &&
          !observation.stockLocomotion && !observation.stockStepper,"Incorrect provider observation");
    check(classic::MovementStage(read,profile,{1,nullptr},0,0)==classic::StartupStage::Provider,
          "Unknown provider accepted");

    check(!route(true, 0), "Accepts a chain without its module owner");
    angels::TraversalView view{read, loc, step, {menu, &f.provider}, angelsBase, Fixture::Region};
    const boss::Reader traversal{&view, angels::TraversalView::Read};
    std::array<std::uint8_t, 7> stepperView{};
    check(traversal.Get(step, stepperView) && stepperView == menu60::kStepperPrefix,
          "Rejects the verified stepper prefix during traversal validation");
    check(read.Get(step, stepperView) && stepperView[0] == 0xE9,
          "Did not preserve the real shared hook");

    f.Put(menu + f.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 1});
    check(!route(), "Accepts engaged DLMM True Flight");
    check(route(false), "Cannot validate startup layout during flight");
    f.Put(menu + f.provider.flightEnabled, std::array<std::uint32_t, 2>{1, 0});
    f.Put(angelsBase + 0x1E9128, std::uint8_t{1});
    check(route(), "Flight outfit takeoff blocks an ordinary aerial palm");
    f.Put(angelsBase + 0x1E9128, std::uint8_t{0});
    f.Put(angelsBase + 0x1E912D, std::uint8_t{1});
    check(!route(), "Accepts active Winged Kliff Flight without an outfit change");
    f.Put(angelsBase + 0x1E912D, std::uint8_t{0});
    f.Put(angelsBase + 0x1E92E8, std::uint64_t{1});
    check(!route(), "Accepts active launch boost");
    f.Put(angelsBase + 0x1E92E8, std::uint64_t{0});
    f.Put(angelsBase + 0x1DED97, std::uint8_t{1});
    f.Put(angelsBase + 0x25B050, UINT64_MAX);
    check(!route(), "Accepts active rocket launch");
    f.Put(angelsBase + 0x25B050, std::uint64_t{0});
    check(route(), "Does not resume after flight");

    auto changedHandler = fixture512::kStepper;
    changedHandler[0] = 0x90;
    f.Put(angelStep, changedHandler);
    check(!route(), "Accepts a changed Angels and Demons handler");
    f.Put(angelStep, fixture512::kStepper);
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{0});
    check(!route(), "Accepts a stale DLMM readiness flag");
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{1});

    std::array<std::uint8_t, 35> changedReturn{};
    check(read.Get(innerStep, changedReturn), "Cannot read the test bridge");
    changedReturn[13] ^= 0x01;
    f.Put(innerStep, changedReturn);
    check(!route(), "Accepts a changed native continuation");
    check(!traversal.Get(step, stepperView), "Normalizes the prefix with a changed native continuation");
    f.Put(loc, menu60::kLocomotionPrefix);
    f.Put(step, menu60::kStepperPrefix);
    f.Put(menu + f.provider.movementReady, std::uint8_t{0});
    f.Put(menu + f.adaptive.stepperReady, std::uint8_t{0});
    check(route(), "Rejects the normal native path");
    if (argc > 1)
        check(VerifyDeployedAngels(argv[1], profile), "Mapped Angels and Demons image failed the movement chain or flight checks");
    std::cout << "Classic movement chain, flight suppression, and native fallback: "
              << failures << " failures\n";
    return failures ? 1 : 0;
}
