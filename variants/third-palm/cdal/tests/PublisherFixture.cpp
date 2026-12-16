#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/PalmPublishPolicy.h"
#include "NativeContract.h"

#include <Windows.h>


#include <array>
#include <cstring>
#include <iostream>
#include <thread>

extern "C" {
void FixturePublisher();
std::uintptr_t FixtureCallFirst(std::uintptr_t, unsigned, unsigned, unsigned);
std::uintptr_t FixtureCallSecond(std::uintptr_t, unsigned, unsigned, unsigned);
std::uintptr_t FixtureCallOther(std::uintptr_t, unsigned, unsigned, unsigned);
extern std::uint8_t FixtureReturnFirst, FixtureReturnSecond;
extern std::uint8_t FixtureMotionSite;
unsigned FixtureMotion(std::uintptr_t, float*, unsigned);
}

namespace {
superjump::NativeSites sites;
std::uintptr_t imageBase;
std::array<unsigned, 2> observed{};
std::array<superjump::PalmPublication, 2> publications{};

void Capture(cdal_context& context) {
    std::uintptr_t returnAddress{};
    std::memcpy(&returnAddress, reinterpret_cast<const void*>(context.rsp), sizeof(returnAddress));
    const auto publication = superjump::ClassifyPalmPublication(
        sites, imageBase, returnAddress, context.rcx, static_cast<std::uint32_t>(context.r9));
    if (publication) {
        const auto index = publication->collectorSite;
        publications[index] = *publication;
        ++observed[index];
    }
}

void Motion(cdal_context& context) {
    if (context.rbx == 0x5000 && context.r13 == 0x5090)
        context.xmm6.f32[1] = 40;
}

}
int main(int argc, char**) {
    imageBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    sites.palmReturnSites = {
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&FixtureReturnFirst) - imageBase),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&FixtureReturnSecond) - imageBase),
    };
    using namespace superjump::port;
    const auto m=reinterpret_cast<uintptr_t>(&FixtureMotionSite),p=reinterpret_cast<uintptr_t>(&FixturePublisher);
    std::string error;
    auto stock=[&](){return !memcmp(&FixtureMotionSite,motionEntry.data(),5) &&
        !memcmp(reinterpret_cast<void*>(p),publishEntry.data(),7);};
    if (!stock()) return 7;
    {
        HookGroup group;
        group.motion=cdal::hooks::MidHook::create_at(m,Motion,{"SJFixture",0},&error);
        if(!group.motion || !group.first.Observe(m,5) || !Entry(m,motionEntry)) {
            std::cerr<<"motion: "<<error<<" byte="<<int(FixtureMotionSite)<<"\\n";return 2;
        }
        // Reject a wrong second witness before publishing either callback.
        auto wrong=publishEntry; wrong[0]^=1;
        if (Entry(p,wrong)) return 3;
        group.Reset();
        std::array<float,4> untouched{1,2,3,4};
        if (!Entry(m,motionEntry) || FixtureMotion(0x5000,untouched.data(),2)!=2 || untouched[1]!=2) return 4;
        group.motion=cdal::hooks::MidHook::create_at(m,Motion,{"SJFixture",0},&error);
        group.publish=cdal::hooks::MidHook::create_at(p,Capture,{"SJFixture",0},&error);
        if (!group.motion || !group.publish || !group.first.Observe(m,5) || !group.second.Observe(p,7) ||
            !group.StillOwned() || !Entry(m,motionEntry) || !Entry(p,publishEntry)) {
            std::cerr<<"group: "<<error<<"\\n";return 5;
        }
        const auto first = FixtureCallFirst(0x1000, 10, 20, 1);
        const auto second = FixtureCallSecond(0x2000, 30, 40, 0);
        const auto unrelated = FixtureCallOther(0x3000, 50, 60, 1);
        std::array<float, 4> delta{1, 2, 3, 4};
        if (first != 0x1001 || second != 0x2000 || unrelated != 0x3001 ||
            observed != std::array<unsigned, 2>{1, 1} ||
            publications[0].nativeState != 0x1000 || !publications[0].accepted ||
            publications[1].nativeState != 0x2000 || publications[1].accepted ||
            FixtureMotion(0x5000, delta.data(), 0) != 1 || delta != std::array<float, 4>{1, 40, 3, 4}) {
            std::cerr << "The group changed native results or misclassified a call.\n";
            return 1;
        }
        delta[1] = 2;
        if (FixtureMotion(0x5000, delta.data(), 2) != 2 || delta != std::array<float, 4>{1, 40, 3, 4}) {
            std::cerr << "Motion hook changed the taken branch.\n";
            return 1;
        }
        delta[1] = 2;
        if (FixtureMotion(0x5100, delta.data(), 2) != 2 || delta != std::array<float, 4>{1, 2, 3, 4}) {
            std::cerr << "Motion hook affected an unrelated body.\n";
            return 1;
        }
        if(FixtureCallSecond(0x2000,0,0,257)!=0x2101 || publications[1].accepted || observed[1]!=2) return 8;
    }
    if (!Entry(m,motionEntry) || !Entry(p,publishEntry) ||
        FixtureCallFirst(0x4000, 0, 0, 1) != 0x4001 || observed[0] != 1) {
        std::cerr << "The isolated group did not restore the original bytes.\n";
        return 1;
    }
    std::cout << "Two-hook group passed: 5+7 byte spans, pre-commit refusal, both motion branches, "
                 "both publisher calls, unrelated caller/body, and inert pass-through.\n";
}
