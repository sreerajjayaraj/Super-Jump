#define SJ_OFFLINE_IMAGE 1
#include "CdalSites.h"
#include "SuperJumpBossNativeProfile.h"
#include <iostream>
#include <filesystem>
namespace cg=superjump::current_game;
using Reader=superjump::boss::Reader;

// Mutate only the buffer returned to the guard. Never write the mapped image.
struct ChangedRead {
    Reader raw;
    uintptr_t address;
    size_t nops{};
    bool observed{};
    static bool Read(void* context,uintptr_t at,void* out,size_t size) {
        auto& view=*static_cast<ChangedRead*>(context);
        if (!view.raw.Bytes(at,out,size)) return false;
        if (view.address>=at && view.address-at<size) {
            auto byte=static_cast<uint8_t*>(out)+(view.address-at);
            if (view.nops) {
                if (view.nops>size-(view.address-at)) return false;
                std::memset(byte,0x90,view.nops);
            } else *byte^=1;
            view.observed=true;
        }
        return true;
    }
    Reader View() { return {this,Read}; }
};

static bool ChangedDependencies(const superjump::port::Contracts& data) {
    using namespace cg;
    const auto base=data.base;
    const Graph<Reader> g{data.raw,base};
    const auto layout=g.MotionLayout();
    if (layout==Layout::Unknown) return false;
    const auto readRelay=g.Pointer(kClientUserActorVtable,0x30);
    const auto writeRelay=g.Pointer(kClientUserActorVtable,0x38);
    const auto getter=g.Relative(readRelay,1,0xe9);
    const auto setter=g.Relative(writeRelay,1,0xe9);
    const bool current=layout==Layout::ReaderLiteral;
    const auto literal=current ? g.Relative(getter+8,2) : g.Relative(setter+5,2);
    const auto other=current ? Layout::WriterLiteral : Layout::ReaderLiteral;
    auto mixed=data;
    mixed.layout=other;
    if (!literal || g.UidMethods(other,readRelay,writeRelay) || mixed.DependenciesMatch()) return false;
    for (size_t i=0;i<19;++i) {
        ChangedRead bad{data.raw,base+kMotion+5+i};
        const auto view=bad.View();
        if (Graph<Reader>{view,base}.MotionLayout()!=Layout::Unknown || !bad.observed) return false;
    }
    for (auto at:{getter+3,setter+3,literal,kClientActorVtable+0x38,kBossCheck+0x137,kModeSwitch+0x90e}) {
        ChangedRead bad{data.raw,base+at};
        if (VerifyBoss(bad.View(),base) || !bad.observed) return false;
    }
    for (auto at:{kGroundedPredicate+7,kAxiomClearLane+0x564,kStepper+0x299,
                  kDispatchSolveMode+(current ? 1701 : 1696),kMotionRootChain+0x530,kAxiomDelay+6}) {
        ChangedRead bad{data.raw,base+at};
        if (VerifyTraversal(bad.View(),base) || !bad.observed) return false;
    }
    // The supported instant Axiom view may remove exactly the six-byte edge.
    for (size_t count:{5u,6u,7u}) {
        ChangedRead edge{data.raw,base+kAxiomDelay,count};
        if (VerifyTraversal(edge.View(),base)!=(count==6) || !edge.observed) return false;
    }
    if (data.palm) {
        for (auto at:{kFirstCall-31,kSecondCall,kPublisher+7,kNativeJumpGate+0x144,
                      kNativeJumpVector+0xc2,kRecordDecode+8,kActionMetadataDecode+0x122,
                      kActionPackageDecode+0x30a,kEffectiveActionSlot+0x15c}) {
            ChangedRead bad{data.raw,base+at};
            if (VerifyPalm(bad.View(),base) || !bad.observed) return false;
        }
    }
    std::cout<<"nativeProfile="<<(current?"4090":"4014")<<" changed reads rejected, Axiom edge verified"<<std::endl;
    return true;
}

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
                     <<" motionWindow="<<(graph.MotionLayout()!=cg::Layout::Unknown)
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
    if (!ChangedDependencies(data)) return 21;
    for (auto field:{&cg::kUserControlled,&cg::kPartsCatch,&cg::kUiManager}) {
        *field+=8;
        if (cg::ValidFields()) return 26;
        *field-=8;
    }
    cg::kManagerDefault+=8; if(cg::VerifyBoss(data.raw,base)) return 22; cg::kManagerDefault-=8;
    cg::kUiQueue+=4; if(cg::VerifyBoss(data.raw,base)) return 23; cg::kUiQueue-=4;
    cg::kControlMovement+=8; if(cg::VerifyTraversal(data.raw,base)) return 24; cg::kControlMovement-=8;
    cg::kAxiomLaneStride+=8; if(cg::VerifyTraversal(data.raw,base)) return 25; cg::kAxiomLaneStride-=8;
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
