#define SJ_OFFLINE_IMAGE 1
#include "CdalSites.h"
#include "SuperJumpBossNativeProfile.h"
#include <iostream>
#include <filesystem>
namespace cg=superjump::current_game;
int wmain(int argc,wchar_t** argv) {
    if(argc!=4) return 2;
    std::wstring_view expect=argv[3];
    auto file=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE) return 3;
    auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
    const auto base=uintptr_t(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
    if(!base) return 4;
    auto nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    std::cout <<std::hex<<"base="<<base<<" preferred="<<nt->OptionalHeader.ImageBase<<std::endl;
    cdal::Options opts{};
    opts.module_base=(const uint8_t*)base;
    opts.module_size=nt->OptionalHeader.SizeOfImage;
    opts.directory=std::filesystem::absolute(argv[2]);
    superjump::port::Binding binding;
    superjump::port::Contracts data;
    bool pass=binding.Resolve(base,data,opts);
    std::cout<<binding.owner<<" resolved="<<pass<<" CDAL="<<cdal::build()<<" database="<<opts.directory
             <<" reason="<<binding.error<<" last="<<cdal::last_error()<<std::endl;
    if (!pass) {
        binding.Off(binding.error.c_str());
        bool inert=!binding.movement.is_on() && !binding.trigger.is_on();
        if (expect==L"missing" && inert && !binding.error.empty()) return 0;
        if (expect==L"bad-field" && inert && binding.error.starts_with("Inconsistent CDAL")) return 0;
        if (expect==L"bad-kind" && inert && binding.error.starts_with("Public CDAL kind mismatch:")) return 0;
        if (expect==L"wrong-site" && inert && binding.error.starts_with("Native entry or call")) return 0;
        // Emit independent diagnostics only for complete, unmodified catalogs.
        // Never turn a failed binding into a passing test or install a hook here.
        if (expect==L"ready" && data.base==base && binding.error.starts_with("Native entry or call")) {
            const cg::Graph<superjump::boss::Reader> graph{data.raw,base};
            std::cerr<<"inert="<<inert
                     <<" motionWindow="<<graph.Code(cg::kMotion+5,19,0x6500a0185ed52646ull)
                     <<" motionOwner="<<superjump::port::SameFunction(base,cg::kLocomotion,cg::kMotionDestination,cg::kWriter+4)
                     <<" actor="<<cg::VerifyBoss(data.raw,base)
                     <<" traversal="<<cg::VerifyTraversal(data.raw,base);
            if (data.palm) std::cerr<<" palmEdges="<<data.Edges()<<" palm="<<cg::VerifyPalm(data.raw,base);
            std::cerr<<std::endl;
        }
        return 6;
    }
    if(expect!=L"ready" || !binding.movement.is_on() || !binding.trigger.is_on()) return 12;
    bool boss=superjump::boss::ValidateProfile(data.raw,base).valid;
    bool traversal=cg::VerifyTraversal(data.raw,base);
    bool actions=!data.palm || cg::VerifyPalm(data.raw,base);
    std::cout<<"owner="<<boss<<" traversal="<<traversal<<" actions="<<actions<<" publisher="<<data.palm<<std::endl;
    if (!boss || !traversal || !actions) return 7;
    ++cg::kRosterCapacity; if(cg::ValidFields()) return 13; --cg::kRosterCapacity;
    ++cg::kUiPendingSubmodes; if(cg::ValidFields()) return 14; --cg::kUiPendingSubmodes;
    ++cg::kManagerLookup; if(cg::VerifyBoss(data.raw,base)) return 15; --cg::kManagerLookup;
    ++cg::kRegistry; if(cg::VerifyBoss(data.raw,base)) return 16; --cg::kRegistry;
    ++cg::kActorPhase; if(cg::VerifyBoss(data.raw,base)) return 17; --cg::kActorPhase;
    ++cg::kCharacterTransfer; if(cg::VerifyBoss(data.raw,base)) return 18; --cg::kCharacterTransfer;
    if (data.palm) {
        ++cg::kActionMetadataDecode;
        if(data.Check() || cg::VerifyPalm(data.raw,base)) return 19;
        --cg::kActionMetadataDecode;
        ++cg::kNativeJumpVector; if(cg::VerifyPalm(data.raw,base)) return 20; --cg::kNativeJumpVector;
    }
    ++cg::kActorRoot; if (cg::VerifyBoss(data.raw,base)) return 8; --cg::kActorRoot;
    ++cg::kWriter; if (data.Check()) return 9; --cg::kWriter;
    ++cg::kGroundedPredicate; if (cg::VerifyTraversal(data.raw,base)) return 10; --cg::kGroundedPredicate;
    if (data.palm) { ++cg::kSecondCall; if(data.Check()) return 11; --cg::kSecondCall; }
    UnmapViewOfFile((void*)base);
    CloseHandle(mapping);CloseHandle(file);
    std::cout<<"positive and changed dependency checks passed"<<std::endl;
}
