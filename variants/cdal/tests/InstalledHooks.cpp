// Exercise the production CDAL enrollment and hook group in a separate test
// process. This is a private mapping, never the user’s running game. The image
// has no entry point invoked and no game functions or external mods run.
#include "CdalSites.h"
#include "SuperJumpBossNativeProfile.h"
#if SJ_PALM
#include "LayoutValidation.h"
#else
#include "MovementStartup.h"
#endif
#include <filesystem>
#include <iostream>
#include <cstdlib>
namespace cg=superjump::current_game;
namespace sp=superjump::port;
// Use the same stock provider views as the worker, including the delta writer
// and the launch-time checks that are separate from the public hook entries.
static bool StockReady(const sp::Contracts& d) {
    const auto profile=superjump::boss::ValidateProfile(d.raw,d.base);
    if (!profile.valid || !cg::VerifyTraversal(d.raw,d.base)) return false;
#if SJ_PALM
    return d.palm && cg::VerifyPalm(d.raw,d.base) &&
        superjump::ValidateGameLayout(d.raw,profile,{},d.sites.palm)==superjump::LayoutResult::Valid &&
        superjump::ResolveMovementPath(d.raw,profile,{},true)==superjump::MovementPath::VerifiedEntry;
#else
    namespace chain=superjump::classic;
    return !d.palm && chain::MovementStage(d.raw,profile,{},0,0)==chain::StartupStage::Ready &&
        chain::BoostMovementReady(d.raw,profile,{},0);
#endif
}
static void Unreachable(cdal_context&) { std::abort(); }
static bool Owned(uint32_t id,uintptr_t at,const char* owner) {
    unsigned found=0;
    for (uint32_t i=0;i<cdal_hook_count();++i) {
        cdal_hook_info h{};
        h.struct_size=sizeof h;
        if(cdal_hook_at(i,&h)!=CDAL_OK) return false;
        if(h.target!=at) continue;
        if(!h.handle || h.kind!=CDAL_HOOK_MID || h.id!=id || h.chain_index ||
           !h.owner || strcmp(owner,h.owner) || (h.foreign && *h.foreign)) return false;
        ++found;
    }
    return found==1;
}
int wmain(int argc,wchar_t** argv) {
    if(argc!=3) return 1;
    HANDLE file=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE) return 2;
    HANDLE map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE,0,0,nullptr);
    CloseHandle(file);
    if(!map) return 3;
    auto base=reinterpret_cast<uintptr_t>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
    CloseHandle(map);
    if(!base) return 4;
    auto pe=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    if(pe->OptionalHeader.ImageBase!=base) return 5;
    cdal::Options opts{};
    opts.module_base=reinterpret_cast<const uint8_t*>(base);
    opts.module_size=pe->OptionalHeader.SizeOfImage;
    opts.directory=std::filesystem::absolute(argv[2]);
    sp::Binding b;
    sp::Contracts d;
    sp::HookGroup hooks;
    if(!b.Resolve(base,d,opts) || !StockReady(d)) {
        std::cerr<<"resolve failed "<<b.error<<std::endl; return 6;
    }
#if SJ_PALM
    bool ready=b.Install(hooks,d,Unreachable,Unreachable);
#else
    bool ready=b.Install(hooks,d,Unreachable);
#endif
    if(!ready || !hooks.StillOwned() || !d.Check() || !StockReady(d)) {
        std::cerr<<"install failed "<<b.error<<" "<<cdal::last_error()<<std::endl; return 7;
    }
    if(!Owned(cdal::ids::PhysicsBody::IntegratePosition_MotionBranch,base+cg::kMotion,b.owner) ||
       (d.palm && !Owned(cdal::ids::Unclassified::ActorVerticalSpeedUpdate,base+cg::kPublisher,b.owner)) ||
       cdal_hook_count()!=(d.palm?2u:1u)) return 8;
    std::cout<<b.owner<<" CDAL hooks by ID verified="<<cdal_hook_count()<<" stockBeforeAndAfter=1 build="<<cdal::build()<<std::endl;
    hooks.Reset();
    if(cdal_hook_count()!=0) return 9;
    // CDAL owns its residual pass-through hooks until this test exits.
    return 0;
}
