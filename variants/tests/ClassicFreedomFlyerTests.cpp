
#include "../double-jump/source/SuperJumpBossGuard.h"
#include "../double-jump/source/SuperJumpTraversalNativeProfile.h"
#include "../shared/ClassicMovement.h"
#include "../shared/FreedomFlyerContract.h"
#include <array>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace superjump;
using namespace superjump::freedom_flyer;

struct Fixture {
    static constexpr uintptr_t game = 0x140000000, site = game+current_game::kDelta;
    static constexpr uintptr_t provider = 0x180000000, relay = 0x13FD90000;
    static constexpr uintptr_t menuOwner = 0x182000000, menuRelay = 0x13FD91000;
    std::array<std::uint8_t,0x1C000> module{};
    std::array<std::uint8_t,18> native{};
    std::array<std::uint8_t,128> cave{kCave};
    std::vector<std::uint8_t> menuModule;
    std::array<std::uint8_t,menu60::kFlightCave.size()> menuCave{};
    Fixture() {
        std::memcpy(module.data()+0xB232,kEmissionWitness.data(),kEmissionWitness.size());
        native=menu60::kStockDelta;
        for (const auto off : {0x180A0,0x180B0})
            for (std::size_t lane=0;lane<4;++lane) Put(off+lane*4,0x3F800000u);
    }
    template<typename T> void Put(std::size_t off,T value) {
        std::memcpy(module.data()+off,&value,sizeof(value));
    }
    template<typename T> void PutMenu(std::size_t off,const T& value) {
        std::memcpy(menuModule.data()+off,&value,sizeof(value));
    }
    void Install() {
        native[0]=0xE9;
        const auto jump=static_cast<std::int32_t>(relay-(site+5));
        std::memcpy(native.data()+1,&jump,4);
        native[5]=native[6]=native[7]=0x90;
        Put(0x18520,relay); Put(0x18528,site); Put(0x186E0,relay+0x800);
        Put(0x18550,std::uint8_t{1});
        const auto ptr=[&](std::size_t at,uintptr_t offset) {
            const auto resolved=provider+offset;
            std::memcpy(cave.data()+at,&resolved,sizeof(resolved));
        };
        ptr(0xB,0x186E8); ptr(0x18,0x180A0); ptr(0x25,0x180B0);
        ptr(0x32,0x18540); ptr(0x6F,0x18530);
        const auto back=static_cast<std::int32_t>(site+8-(relay+128));
        std::memcpy(cave.data()+0x7C,&back,4);
    }
    void InstallMenu(const menu60::Profile& profile) {
        const auto& writer=*menu60::FlightWriterFor(&profile);
        menuModule.resize(profile.imageSize);
        constexpr uintptr_t writerSite=site+menu60::kDeltaPrefixSize;
        native[8]=0xE9;
        const auto jump=static_cast<std::int32_t>(menuRelay-(writerSite+5));
        std::memcpy(native.data()+9,&jump,sizeof(jump));
        std::memset(native.data()+13,0x90,5);
        menuCave=menu60::kFlightCave;
        for (std::size_t i=0;i<menu60::kFlightCaveAddresses.size();++i) {
            const auto value=i<writer.slots.size()?menuOwner+writer.slots[i]:writerSite+10;
            std::memcpy(menuCave.data()+menu60::kFlightCaveAddresses[i],&value,sizeof(value));
        }
        std::array<std::uint8_t,10> patch{};
        std::memcpy(patch.data(),native.data()+8,patch.size());
        PutMenu(writer.published,writerSite);
        PutMenu(writer.patch,patch);
        PutMenu(writer.target,writerSite);
        PutMenu(writer.slots[2],std::array<std::uint32_t,4>{0x3F800000,0x3F800000,0x3F800000,0x3F800000});
        PutMenu(writer.slots[5],std::array<std::uint32_t,3>{0,0x3DCCCCCD,0});
        PutMenu(profile.flightEnabled,std::array<std::uint32_t,2>{1,0});
    }
    static bool Read(void* user,uintptr_t at,void* dest,std::size_t size) {
        const auto& f=*static_cast<Fixture*>(user);
        const auto copy=[&](const auto& bytes,uintptr_t base) {
            if (at<base || size>bytes.size() || at-base>bytes.size()-size) return false;
            std::memcpy(dest,bytes.data()+at-base,size);
            return true;
        };
        return copy(f.native,site)||copy(f.module,provider)||copy(f.cave,relay)||
               copy(f.menuModule,menuOwner)||copy(f.menuCave,menuRelay);
    }
    static bool Exec(void*,uintptr_t at,std::size_t n) {
        return (at==relay && n==kCave.size()) || (at==menuRelay && n==menu60::kFlightCave.size());
    }
    boss::Reader Reader() { return {this,Read}; }
    Evidence Check(bool boost) { return Verify(Reader(),game,site,provider,boost,Exec); }
};

int main() {
    Fixture f;
    unsigned fail=0, count=0;
    const auto check=[&](bool pass,const char* desc) {
        ++count;
        if(!pass) { ++fail; std::printf("FAIL %s\n",desc); }
    };
    check(f.Check(true).verified && !f.Check(true).patched,"stock game while a neutral provider is present");
    f.Install();
    const auto proof=f.Check(true);
    check(proof.verified && proof.patched,"verified idle provider can coexist");
    boss::Profile profile{};
    profile.base=Fixture::game;
    profile.current_layout=true;
    const auto canBoost=[&](bool boost) {
#ifdef BEFORE_FREEDOM_FLYER
        return classic::DeltaReady(f.Reader(),profile,{},boost);
#else
        return classic::DeltaReady(f.Reader(),profile,{},boost,Fixture::provider,Fixture::Exec);
#endif
    };
    check(canBoost(false) && canBoost(true),"3840 classic admits the recognized installed neutral writer");
    check(!classic::DeltaReady(f.Reader(),profile,{},true),"3840 classic rejects unowned DELTA edit");
    View normalized{f.Reader(),Fixture::site,proof};
    std::array<std::uint8_t,18> sample{};
    check(normalized.Reader().Get(Fixture::site,sample) &&
          std::equal(kStock.begin(),kStock.end(),sample.begin()) && sample[8]==f.native[8],
          "normalization covers the eight approved provider bytes and leaves the next writer visible");
    f.Put(0x18544,0x3F000000u);
    check(f.Check(false).verified && !f.Check(true).verified,
          "active flight installs the independent group but suppresses jump mutation");
    check(canBoost(false) && !canBoost(true),"3840 classic yields to active FreedomFlyer");
    f.Put(0x18544,0u); f.Put(0x180B4,0x3F800000u);
    check(f.Check(true).verified,"return to neutral permits native jump ownership");
    check(canBoost(true),"3840 classic resumes when the writer goes neutral");
    f.native[8]^=1;
    check(!canBoost(true),"3840 classic refuses a mutation after the approved eight bytes");
    f.native[8]^=1;
    f.cave[0x7C]^=1;
    check(!f.Check(false).verified,"changed continuation cannot be normalized");
    check(!canBoost(false),"3840 classic refuses a changed FreedomFlyer continuation");
    f.cave[0x7C]^=1;
    f.Put(0x18528,Fixture::site+1);
    check(!f.Check(true).verified,"stale foreign publication fails");
    f.Put(0x18528,Fixture::site); f.native[6]^=1;
    check(!normalized.Reader().Get(Fixture::site,sample),"changed live entry cannot reuse the prior witness");
    f.native[6]^=1; f.module[0xB232]^=1;
    check(!f.Check(false).verified,"unrecognized provider cannot install the verified read view");

    const auto& menu=menu60::kMenu604;
    const menu60::Provider menuProvider{Fixture::menuOwner,&menu};
    f.module[0xB232]^=1;
    f.InstallMenu(menu);
    const auto delivery=[&](bool forBoost) {
        return classic::DeltaReady(f.Reader(),profile,menuProvider,forBoost,Fixture::provider,Fixture::Exec);
    };
    check(delivery(false) && delivery(true),"3840 admits both independently verified idle writers");
    f.PutMenu(menu.flightEnabled+4,std::uint32_t{1});
    check(delivery(false) && !delivery(true),"DLMM engagement suppresses delivery while the producer stays installed");
    f.PutMenu(menu.flightEnabled+4,std::uint32_t{0});
    f.Put(0x18544,0x3F800000u);
    check(delivery(false) && !delivery(true),"FreedomFlyer engagement also suppresses delivery with DLMM present");
    f.Put(0x18544,0u);
    check(delivery(true),"restoring both writers to neutral resumes delivery");
    f.menuCave.back()^=1;
    check(!delivery(false),"foreign writer-tail changes refuse the combined ownership proof");
    f.menuCave.back()^=1;
    std::copy(kStock.begin(),kStock.end(),f.native.begin());
    check(classic::DeltaReady(f.Reader(),profile,menuProvider,true,0,Fixture::Exec),
          "3840 also supports a verified idle DLMM writer without FreedomFlyer");
    std::printf("FreedomFlyer coexistence checks=%u failures=%u\n",count,fail);
    return fail ? 1 : 0;
}
