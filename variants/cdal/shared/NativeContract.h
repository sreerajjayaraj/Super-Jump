#pragma once
#include "CurrentGameplayLayout.h"
#include "SiteResolver.h"
#include "SuperJumpBossGuard.h"
namespace superjump {
inline bool ReadGameMemory(void*, std::uintptr_t address, void* output, std::size_t size) noexcept {
    constexpr std::uintptr_t limit = 0x800000000000ULL;
    if (address < 0x10000 || address >= limit || !size || size > limit - address || !output) return false;
    __try {
        std::memcpy(output, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER :
                EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

namespace port {
using namespace current_game;
inline constexpr std::array<uint8_t,5> motionEntry{0x74,0x3e,0x0f,0x28,0xc6};
inline constexpr std::array<uint8_t,7> publishEntry{0x48,0x8b,0xc4,0x48,0x89,0x58,0x08};
template<size_t N> bool Entry(uintptr_t at,const std::array<uint8_t,N>& bytes) {
    auto original=cdal::hooks::read_original(at,N);
    return original.size()==N && !std::memcmp(bytes.data(),original.data(),N);
}
// PE exception directory. Verify callbacks, their continuations and both call
// instructions lie within their expected functions, including in mapped tests.
inline bool SameFunction(uintptr_t base,uintptr_t start,uintptr_t first,uintptr_t last) {
    IMAGE_DOS_HEADER dos{}; IMAGE_NT_HEADERS64 nt{};
    if(!ReadGameMemory(nullptr,base,&dos,sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       !ReadGameMemory(nullptr,base+dos.e_lfanew,&nt,sizeof(nt)) ||
       nt.Signature!=IMAGE_NT_SIGNATURE || nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64) return false;
    auto dir=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if(!dir.VirtualAddress || !Image(base,base+dir.VirtualAddress,dir.Size,false)) return false;
    if (last<first || first<start || !Image(base,base+first,last-first+1,true)) return false;
    auto lookup=[&](uintptr_t pc,RUNTIME_FUNCTION& item) {
        size_t lo=0,hi=dir.Size/sizeof(item);
        while(lo<hi) {
            auto i=(lo+hi)/2;
            if (!ReadGameMemory(nullptr,base+dir.VirtualAddress+i*sizeof(item),&item,sizeof(item))) return false;
            if(pc<item.BeginAddress) hi=i;
            else if(pc>=item.EndAddress) lo=i+1;
            else return true;
        }
        return false;
    };
    // The integrator has multiple .pdata intervals. Each embedded parent
    // must match the real directory entry and lead back to the CDAL owner.
    RUNTIME_FUNCTION current{};
    if (!lookup(first,current) || last>=current.EndAddress) return false;
    for (unsigned hops=0;hops<16;hops++) {
        std::array<uint8_t,4> header{};
        const auto unwind=base+current.UnwindData;
        if (!Image(base,unwind,4,false) || !ReadGameMemory(nullptr,unwind,header.data(),4) ||
            (header[0]&7)!=1) return false;
        if (!(header[0]&0x20)) return current.BeginAddress==start;
        const auto previous=unwind+4+2*((header[2]+1)&~1);
        RUNTIME_FUNCTION parent{},actual{};
        if (!Image(base,previous,sizeof(parent),false) ||
            !ReadGameMemory(nullptr,previous,&parent,sizeof(parent)) ||
            parent.BeginAddress>=current.BeginAddress || parent.BeginAddress<start ||
            !lookup(parent.BeginAddress,actual) || memcmp(&parent,&actual,sizeof(parent))) return false;
        current=parent;
    }
    return false;
}
struct Contracts {
    NativeSites sites;
    uintptr_t base{};
    bool palm{};
    const boss::Reader raw{nullptr,ReadGameMemory};
    Layout layout{Layout::Unknown};
    void BindImage(uintptr_t image) {
        base=image;
        layout=Graph<boss::Reader>{raw,base}.MotionLayout();
        sites.motion=uint32_t(kMotion);
    }
    bool Edges() const {
        const Graph<boss::Reader> g{raw,base};
        return kFirstCall!=kSecondCall &&
            g.Relative(kActionPackageDecode+0x5ec,1,0xe8)==kActionMetadataDecode &&
            SameFunction(base,kActionMetadataDecode,kActionMetadataDecode+0x122,
                         kActionMetadataDecode+0x122+1565-1) &&
            g.Relative(kFirstCall,1,0xe8)==kPublisher && g.Relative(kSecondCall,1,0xe8)==kPublisher &&
            g.Relative(kFirstCall-31,1,0xe8)==kNativeJumpGate &&
            g.Relative(kSecondCall-31,1,0xe8)==kNativeJumpGate &&
            g.Code(kFirstCall-44,49,0xff8ec435d1c72eeaull) && g.Code(kSecondCall-44,49,0x00e37fda1d1c0d22ull);
    }
    bool DependenciesMatch() const {
        const Graph<boss::Reader> g{raw,base};
        return g.Code(kMotion-9,9,0xb9f91bf3c4d8a0ceull) && g.Code(kMotion+0x40,13,0x596bc61192602ce3ull) &&
            layout!=Layout::Unknown && g.MotionLayout()==layout &&
            g.Code(kMotionDestination,7,0x77e850d4b71f9c3bull) && kAddition==kDelta+8 && kWriter==kDelta+13 &&
            (!palm || Edges());
    }
    bool Check() const {
        return DependenciesMatch() && SameFunction(base,kLocomotion,kMotionDestination,kWriter+4) &&
            kMotionDestination<kMotion && kMotion+0x4d<kDelta &&
            Entry(base+kMotion,motionEntry) &&
            (!palm || (SameFunction(base,kNativeCollector,kFirstCall-44,kSecondCall+5) &&
                       SameFunction(base,kPublisher,kPublisher,kPublisher+7) &&
                       Entry(base+kPublisher,publishEntry)));
    }
};
struct Patch {
    uintptr_t at{};
    std::array<uint8_t,7> live{};
    size_t size{};
    bool Observe(uintptr_t address,size_t n) {
        at=address;size=n;
        return n<=live.size() && ReadGameMemory(nullptr,at,live.data(),n) && live[0]==0xe9;
    }
    bool Matches() const noexcept {
        std::array<uint8_t,7> actual{};
        return at && ReadGameMemory(nullptr,at,actual.data(),size) && !memcmp(actual.data(),live.data(),size);
    }
};
struct HookGroup {
    cdal::hooks::MidHook motion,publish;
    Patch first,second;
    bool StillOwned() const noexcept { return first.Matches() && (!second.at || second.Matches()); }
    void Reset() { publish.reset(); motion.reset(); }
};
}
}
