#ifdef NDEBUG
#undef NDEBUG
#endif
#include "SuperJumpBossGuard.h"
#include <cassert>
#include <cstring>
#include <array>
using namespace superjump;
static std::array<uint8_t,0x20000> memory{};
static bool changing=false;
static unsigned reads=0;
static bool read(void*,uintptr_t at,void* out,size_t n) {
    if(at>=memory.size() || n>memory.size()-at) return false;
    if (at==0x110d8 && changing && ++reads==2) { memset(out,0,n);return true; }
    memcpy(out,&memory[at],n);
    return true;
}
template<typename T=uintptr_t> void put(uintptr_t at,uintptr_t value) {
    T v=static_cast<T>(value);memcpy(&memory.at(at),&v,sizeof(v));
}
int main(){
    constexpr uintptr_t ctx=0x10000,user=0x11000,reg=0x12000,buckets=0x13000,slots=0x14000;
    // Fixture fields mirror the published actor layout, independent of production initialization.
    current_game::kActorParts=0x68;
    current_game::kPartsStatus=0x20;
    current_game::kCharacterRow=0x30;
    current_game::kRosterArray=0x148;
    current_game::kRosterCount=0x150;
    current_game::kRosterCapacity=0x154;
    current_game::kManager=0x500;
    current_game::kUserControlled=0xd8;
    current_game::kManagerDefault=0x50;
    boss::Profile p{};p.current_layout=true;p.valid=true;p.verified_control_roster=true;
    p.base=0x20000;p.player_vtable=0x21000;p.info_slot=0x16000;p.general_vtables={0x22000,0x23000,0x24000};
    put(ctx,p.base+current_game::kManager);put(ctx+8,reg);put(ctx+0x58,user);
    put(user,p.player_vtable);put(user+0xd8,0x18000);
    put<uint32_t>(reg+0x88,1);put<uint32_t>(reg+0x8c,2);
    put(reg+0x98,buckets);put(reg+0xa0,slots);put<uint32_t>(buckets,2);
    put(p.info_slot,0x16100);put<uint32_t>(0x16120,1);put(0x16118,0x16200);
    put(0x16220,0x16300);put<uint32_t>(0x16300,1);
    for(unsigned i=0;i<2;i++){
        auto uid=42+i;auto actor=0x18000+i*0x1000;auto node=0x15000+0x100*i;
        put<uint32_t>(buckets+8+8*i,uid);put<uint32_t>(buckets+12+8*i,i);
        put(slots+8*i,node);put<uint32_t>(node+4,uid);put(node+8,actor);
        put(actor,p.general_vtables[0]);put<uint8_t>(actor+0x5e,16);put<uint32_t>(actor+0x60,uid);
        put(actor+0x68,actor+0x200);put(actor+0x220,actor+0x300);
        put<uint8_t>(actor+0x94,1);put(actor+0xa0,user);
    }
    boss::Reader r{nullptr,read};
    auto sample=[&](){boss::g_activeActorHint.store(0);return boss::ReadActiveActor(r,p,ctx);};
    assert(sample()==0x18000);
    put(ctx+0x50,0x19000);assert(!sample()); // competing local actors
    put(0x190a0,user+1);assert(sample()==0x18000);
    put<uint8_t>(0x1805e,0);assert(!sample()); // recycled UID
    put<uint8_t>(0x1805e,16);changing=true;assert(!sample());
    changing=false;put(user,0x32000);assert(!sample()); // untyped slot
    put(ctx+0x50,0x18000);assert(sample()==0x18000); // independently verified default
    put<uint8_t>(0x18094,0);assert(!sample());
}
