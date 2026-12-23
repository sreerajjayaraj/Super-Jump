#pragma once
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <cdal/cdal.hpp>
#include <cdal/hooks.hpp>
#include <cdal/ids.hpp>

namespace superjump::current_game {
// Address fields are populated once on the worker, before publishing any callbacks.
inline constexpr uintptr_t kCharacterInfoCount=0x20;
inline constexpr uintptr_t kCharacterInfoEntries=0x18;
inline constexpr uintptr_t kCharacterInfoStride=0x30;
inline constexpr uintptr_t kCharacterInfoPointer=0x20;
inline constexpr uintptr_t kCharacterKey=0x0;
inline constexpr uintptr_t kBossFlag=0x22;
inline constexpr uintptr_t kGroundEnabled=0x10C8;
inline constexpr uintptr_t kGroundId=0x10A8;
inline constexpr uintptr_t kGroundFallback=0x10C9;
inline constexpr uintptr_t kContactGrounded=0x460;
inline constexpr uintptr_t kContactFallback=0x2FE;
inline constexpr uintptr_t kContactFrameBody=0x2D0;
// Published field offsets are populated before profiles or callbacks are enabled.
inline uintptr_t kManagerLookup{}, kActorPhase{}, kCharacterTransfer{};
inline uintptr_t kWorldManager{};
inline uintptr_t kManagerDefault{};
inline uintptr_t kUserControlled{};
inline uintptr_t kActorParts{};
inline uintptr_t kPartsStatus{};
inline uintptr_t kPartsController{};
inline uintptr_t kCharacterRow{};
inline uintptr_t kAxiomLane{};
inline uintptr_t kAxiomLaneStride{};
inline uintptr_t kUiSubmode{};
inline uintptr_t kPartsCatch{};
inline uintptr_t kCatchOwner{};
inline uintptr_t kControlMovement{};
inline uintptr_t kMovementPhysics{};
inline uintptr_t kRosterArray{};
inline uintptr_t kRosterCount{};
inline uintptr_t kRosterCapacity{};
inline uintptr_t kUiManager{};
inline uintptr_t kUiActive{};
inline uintptr_t kUiPendingModes{};
inline uintptr_t kUiPendingSubmodes{};
inline uintptr_t kUiDirty{};
inline uintptr_t kUiQueue{};

inline bool ValidFields() {
    // The roster is sampled as one pointer/count/capacity tuple. The two UI
    // arrays are read as 7 and 18 bytes. Do not accept overlapping fields.
    for (auto field : {kWorldManager,kManagerDefault,kUserControlled,kActorParts,kPartsStatus,
                       kPartsController,kPartsCatch,kCatchOwner,kControlMovement,kMovementPhysics,
                       kRosterArray,kUiManager})
        if (!field || field%alignof(uintptr_t)) return false;
    // These three public links have no direct displacement in the code windows
    // below. Both reviewed layouts agree. Alignment alone cannot prove a link.
    if (kUserControlled!=0xd8 || kPartsCatch!=0x78 || kUiManager!=0x98) return false;
    return kRosterCount==kRosterArray+sizeof(uintptr_t) && kRosterCapacity==kRosterCount+4 &&
        kPartsStatus!=kPartsController && kPartsCatch!=kPartsController && kPartsStatus!=kPartsCatch &&
        kCharacterRow && kCharacterRow%2==0 && kAxiomLane && kAxiomLaneStride>=8 &&
        kAxiomLaneStride%8==0 && kAxiomLane+kAxiomLaneStride<0x10000 &&
        kUiActive && kUiActive<kUiSubmode && kUiSubmode<kUiPendingModes &&
        kUiPendingSubmodes==kUiPendingModes+7 && kUiPendingSubmodes+18<=kUiDirty &&
        kUiDirty<kUiQueue && kUiQueue%4==0;
}
inline constexpr uintptr_t kManagerUser=0x58;
inline uintptr_t kActorRoot{};
inline uintptr_t kClientUserActorVtable{};
inline uintptr_t kManager{};
inline uintptr_t kClientNormalInGameActorVtable{};
inline uintptr_t kClientChildOnlyInGameActorVtable{};
inline uintptr_t kCharacterInfo{};
inline uintptr_t kCharacterInfoLookup{};
inline uintptr_t kUiRoot{};
inline uintptr_t kModeSwitch{};
inline uintptr_t kAxiomVtable{};
inline uintptr_t kAxiomDelay{};
inline uintptr_t kStepper{};
inline uintptr_t kLocomotion{};
inline uintptr_t kDelta{};
inline uintptr_t kAddition{};
inline uintptr_t kWriter{};
inline uintptr_t kMotionDestination{};
inline uintptr_t kContactDispatch{};
inline uintptr_t kAxiomUpdateLane{};
inline uintptr_t kBossEngagement{};
inline uintptr_t kDefaultActorAndAcquire{};
inline uintptr_t kBossEligibilityAndActorTypeTable{};
inline uintptr_t kBossCheck{};
inline uintptr_t kGroundedDispatchRelay{};
inline uintptr_t kGeneralSelector{};
inline uintptr_t kAxiomComponentUpdate{};
inline uintptr_t kGroundedPredicate{};
inline uintptr_t kPublisher{};
inline uintptr_t kEffectiveActionSlot{};
inline uintptr_t kRecordDecode{};
inline uintptr_t kActionPackageDecode{};
inline uintptr_t kClientActorVtable{};
inline uintptr_t kCommonActorVtable{};
inline uintptr_t kGroundTable{};
inline uintptr_t kRegistry{};
inline uintptr_t kCompareTargetCtor{};
inline uintptr_t kAxiomClearLane{};
inline uintptr_t kCatchStateClear{};
inline uintptr_t kDispatchSolveMode{};
inline uintptr_t kMotionBodyChain{};
inline uintptr_t kMotionRootChain{};
inline uintptr_t kMotion{};
inline uintptr_t kNativeCollector{};
inline uintptr_t kFirstCall{};
inline uintptr_t kSecondCall{};
inline uintptr_t kRecordClipResolver{};
inline uintptr_t kActionMetadataDecode{};
inline uintptr_t kNativeJumpGate{};
inline uintptr_t kNativeJumpVector{};

inline bool Image(uintptr_t base, uintptr_t address, size_t size, bool code) {
    MEMORY_BASIC_INFORMATION m{};
    if (!base || !size || address<base || address+size<address ||
        VirtualQuery(reinterpret_cast<const void*>(address),&m,sizeof(m))!=sizeof(m) ||
        m.State!=MEM_COMMIT || m.Type!=MEM_IMAGE || uintptr_t(m.AllocationBase)!=base ||
        (m.Protect&(PAGE_NOACCESS|PAGE_GUARD)) ||
        address+size>uintptr_t(m.BaseAddress)+m.RegionSize) return false;
    const auto p=m.Protect&255;
#if defined(SJ_OFFLINE_IMAGE)
    // SEC_IMAGE_NO_EXECUTE drops executable protection. Check PE section
    // characteristics in the isolated read-only mapping instead.
    if (code) {
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        auto sec=IMAGE_FIRST_SECTION(nt);
        for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++,++sec)
            if ((sec->Characteristics&IMAGE_SCN_MEM_EXECUTE) && address>=base+sec->VirtualAddress &&
                address+size<=base+sec->VirtualAddress+sec->Misc.VirtualSize) return true;
        return false;
    }
#endif
    return !code || p==PAGE_EXECUTE_READ || p==PAGE_EXECUTE_WRITECOPY || p==PAGE_EXECUTE_READWRITE;
}
inline bool Bind(uintptr_t& field,uintptr_t base,uintptr_t address,bool code=true) {
    if (!Image(base,address,code?1:8,code) || address==base || address-base>UINT32_MAX) return false;
    field=address-base;
    return true;
}

// Select a single coherent native profile from the unhooked motion continuation.
// The catalog supplies locations, not permission to combine windows across builds.
// The two profiles differ in which UID accessor reads a separate literal.
// Window arguments are ordered writer literal (4014), then reader literal (4090).
enum class Layout { Unknown, WriterLiteral, ReaderLiteral };

// A fingerprint covers only the bounded instruction range at a resolved site.
// Read through verified provider views and never rewrite game or provider memory.
template<class R> struct Graph {
    const R& r;
    uintptr_t base;
    uintptr_t Pointer(uintptr_t table, unsigned slot) const {
        uintptr_t p{};
        if (!table || !Image(base,base+table+slot,8,false) || !r.Get(base+table+slot,p)) return 0;
#ifdef SJ_OFFLINE_IMAGE
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto preferred=nt->OptionalHeader.ImageBase;
        if(p>=preferred && p-preferred<nt->OptionalHeader.SizeOfImage) p=base+(p-preferred);
#endif
        return Image(base,p,1,true)?p-base:0;
    }
    uintptr_t Relative(uintptr_t ins, unsigned operand, int opcode=-1) const {
        uint8_t first{}; int32_t d{};
        if (!ins || !Image(base,base+ins,operand+4,true) || !r.Get(base+ins,first) ||
            (opcode>=0 && first!=opcode) || !r.Get(base+ins+operand,d)) return 0;
        const auto target=base+ins+operand+4+d;
        return Image(base,target,1,false)?target-base:0;
    }
    template<class T> bool Operand(uintptr_t at,uintptr_t expected) const {
        T value{};
        return Image(base,base+at,sizeof(T),true) && r.Get(base+at,value) && value==expected;
    }
    uint64_t Digest(uintptr_t at,size_t len,bool axiom=false) const {
        if (!at || !Image(base,base+at,len,true)) return 0;
        std::array<uint8_t,256> block{};
        uint64_t digest=14695981039346656037ull;
        for (size_t offset=0;offset<len;) {
            const auto n=(std::min)(len-offset,block.size());
            if (!r.Bytes(base+at+offset,block.data(),n)) return 0;
            if (axiom && kAxiomDelay>=at+offset && kAxiomDelay+6<=at+offset+n) {
                auto op=block.data()+(kAxiomDelay-at-offset);
                if (std::all_of(op,op+6,[](auto b){return b==0x90;})) {
                    // The supported instant Axiom provider removes just this back edge.
                    op[0]=0x0f; op[1]=0x86;
                    const int32_t rel=-214;
                    std::memcpy(op+2,&rel,4);
                }
            }
            for(size_t i=0;i<n;i++) digest=(digest^block[i])*1099511628211ull;
            offset+=n;
        }
        return digest;
    }
    bool Code(uintptr_t at,size_t len,uint64_t expected,bool axiom=false) const {
        return expected && Digest(at,len,axiom)==expected;
    }
    Layout MotionLayout() const {
        // DPPS xmm0,xmm6,7F / UCOMISS xmm0,[rip+disp32] / JBE CopyStep.
        // Include both displacements and prove the public continuation separately.
        if (!kMotion || !kDelta || Relative(kMotion+0x12,2,0x0f)!=kDelta) return Layout::Unknown;
        switch (Digest(kMotion+5,19)) {
            case 0x6500a0185ed52646ull: return Layout::WriterLiteral;
            case 0x1647cc19ca63463bull: return Layout::ReaderLiteral;
            default: return Layout::Unknown;
        }
    }
    bool Window(Layout layout,uintptr_t at,size_t len,uint64_t steam4014,uint64_t steam4090,
                bool axiom=false) const {
        switch (layout) {
            case Layout::WriterLiteral: return Code(at,len,steam4014,axiom);
            case Layout::ReaderLiteral: return Code(at,len,steam4090,axiom);
            default: return false;
        }
    }
    bool UidMethods(Layout layout,uintptr_t readRelay,uintptr_t writeRelay) const {
        const auto getter=Relative(readRelay,1,0xe9), setter=Relative(writeRelay,1,0xe9);
        if (!getter || !setter) return false;
        // Both methods operate on actor+0x60. The getter adds 0x100000 before
        // shifting right 20. The setter clears bits 20..27, then inserts DL.
        uintptr_t literal{};
        uint32_t value{};
        switch (layout) {
            case Layout::WriterLiteral:
                literal=Relative(setter+5,2,0x03);
                return Code(getter,12,0x29d10f7806d07842ull) &&
                       Code(setter,24,0xa9268e03d5f0fbd6ull) &&
                       literal && Image(base,base+literal,4,false) && r.Get(base+literal,value) &&
                       value==0x57e4c0a1u && 0x982b3f5eu+value==0xf00fffffu;
            case Layout::ReaderLiteral:
                // The mask is now immediate. The getter uses a RIP-relative addend.
                literal=Relative(getter+8,2,0x03);
                return Code(getter,18,0x4a1d6d7deb83fda4ull) &&
                       Code(setter,17,0xd1929a1a24c900b3ull) &&
                       Operand<uint32_t>(setter+3,0xf00fffffu) &&
                       literal && Image(base,base+literal,4,false) && r.Get(base+literal,value) &&
                       value-0x8b389ddeu==0x100000u;
            default: return false;
        }
    }
};
template<class R> bool VerifyBoss(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
    const auto layout=g.MotionLayout();
    if (layout==Layout::Unknown) return false;
    const auto user=kClientUserActorVtable, general=kClientActorVtable;
    const auto uid=g.Pointer(user,0x30), writer=g.Pointer(user,0x38);
    const auto acquire=g.Pointer(general,0xc0), userAcquire=g.Pointer(user,0xc0);
    const auto select=g.Pointer(user,0x188);
    for(auto table:{general,kClientNormalInGameActorVtable,kClientChildOnlyInGameActorVtable,kCommonActorVtable}) {
        if (g.Pointer(table,0x30)!=uid || g.Pointer(table,0x38)!=writer ||
            g.Pointer(table,0xc0)!=acquire ||
            g.Pointer(table,0x188)!=(table==kCommonActorVtable?select:kGeneralSelector) ||
            (table!=kCommonActorVtable && g.Pointer(table,0x368)!=kGroundedPredicate)) return false;
    }
    const auto opponentRelay=g.Relative(kBossCheck+0xb7,1,0xe8);
    if (!g.UidMethods(layout,uid,writer) ||
        kUiRoot!=kActorRoot+0x58 ||
        !g.template Operand<uint8_t>(kAxiomComponentUpdate+0x40,kWorldManager) ||
        !g.template Operand<uint8_t>(kAxiomComponentUpdate+0x3c,kCatchOwner) ||
        !g.template Operand<uint8_t>(kDefaultActorAndAcquire+0x1d,kManagerDefault) ||
        !g.template Operand<uint8_t>(kBossCheck+0x12e,kActorParts) ||
        !g.template Operand<uint8_t>(kBossCheck+0x132,kPartsStatus) ||
        !g.template Operand<uint8_t>(kBossCheck+0x136,kCharacterRow) ||
        !g.template Operand<uint8_t>(kModeSwitch+0x8fb,kUiActive) ||
        !g.template Operand<uint8_t>(kModeSwitch+0x90e,kUiSubmode) ||
        !g.template Operand<uint8_t>(kModeSwitch+0x9b,kUiPendingSubmodes) ||
        !g.template Operand<uint8_t>(kModeSwitch+0xb5,kUiDirty) ||
        !g.template Operand<uint32_t>(kModeSwitch+0x4a,kUiQueue) ||
        g.Pointer(kManager,0x28)!=kManagerLookup ||
        g.Relative(kManagerLookup+0x11c,1,0xe8)!=kRegistry ||
        g.Relative(kCharacterTransfer+0x260,1,0xe8)!=kCharacterInfoLookup ||
        g.Relative(userAcquire,1,0xe9)!=g.Relative(acquire+4,1,0xe9) ||
        g.Relative(kAxiomComponentUpdate+0x1c,3)!=kActorRoot ||
        g.Relative(kBossCheck+0x3b,1,0xe8)!=kBossEligibilityAndActorTypeTable ||
        g.Relative(kBossEligibilityAndActorTypeTable+0x5f,1,0xe9)!=kBossEngagement ||
        g.Relative(kBossCheck+0x137,3)!=kCharacterInfo ||
        g.Relative(kBossCheck+0x13e,1,0xe8)!=kCharacterInfoLookup) return false;
    if (!g.template Operand<uint32_t>(kActorPhase+0x32a,kRosterArray)) return false;
    return
        g.Window(layout,kAxiomComponentUpdate+0x1c, 67, 0x125573dc403bc582ull, 0xe74960f12fad8873ull) // WorldRootAndControl
        && g.Code((kActorPhase+0x323), 15, 0x3d14145958ffd66aull) // RosterUse
        && g.Window(layout,kDefaultActorAndAcquire, 140, 0xe9856c114275f04dull, 0xca05ac2d548970a5ull) // DefaultActorAndAcquire
        && g.Code((kManagerLookup+0x5b), 14, 0xd46dde1b56a115a4ull) // ActorUidType
        && g.Window(layout,(kManagerLookup+0x116), 57, 0xe41fe4fae9bf86c1ull, 0xa25409ec8d0c17ceull) // FindActorAndAcquire
        && g.Code(kRegistry, 125, 0x6c7a19ea64a20cf3ull) // Registry
        && g.Window(layout,kBossEligibilityAndActorTypeTable, 132, 0x183b8d37b6823015ull, 0x1b62f08fbbe6dbcdull) // BossEligibilityAndActorTypeTable
        && g.Code(kBossEngagement, 142, 0x7eb731518058d128ull) // BossEngagement
        && g.Code(select, 3, 0x62941518298855c4ull) // UserSelector
        && g.Code(kGeneralSelector, 23, 0x157b62fe583616b3ull) // GeneralSelector
        && g.Window(layout,kBossCheck, 479, 0xfc423766cf69f473ull, 0x2fdb96098100c75dull) // BossCheck
        && g.Window(layout,opponentRelay, 5, 0x27636dde7b4f6d9cull, 0xe15d7ab69d1c1c1cull) // OpponentListsRelay
        && g.Window(layout,g.Relative(opponentRelay,1,0xe9), 204, 0x75885e01197f799cull, 0x5cc152bf0867dd6dull) // OpponentLists
        && g.Window(layout,kCharacterInfoLookup, 327, 0xe9e9cbb39888b8d8ull, 0xf6179be5b701abf8ull) // CharacterInfoLookup
        && g.Window(layout,(kCharacterTransfer+0x260), 28, 0xda2f40214c98fd16ull, 0x1900497468468367ull) // CharacterKeyReader
        && g.Window(layout,userAcquire, 5, 0x0d522bb471a83dbaull, 0xef7c6c6fa7b9792bull) // UserAcquireRelay
        && g.Window(layout,acquire, 9, 0xe7a6c7d0533395b9ull, 0x25b08f013cbf6080ull) // ActorAcquireRelay
        && g.Window(layout,g.Relative(userAcquire,1,0xe9), 211, 0xf23a97fb2ffc2da7ull, 0xc084b21c679d82abull) // ActorAcquire
        && g.Window(layout,uid, 5, 0x7d181c041a6a7e7bull, 0x6202a1ecca06a64eull) // UidNativeRelay
        && g.Window(layout,writer, 5, 0x2b4c686aad6b023cull, 0x581f5b0252a4e891ull) // UidWriterRelay
        && g.Code(kModeSwitch+0x44, 148, 0x3edd8027eb90a9a2ull) // UiModeSelect
        && g.Window(layout,kModeSwitch+0x222, 102, 0xaceff3416f44c79eull, 0x5db1a9189ce2ce1bull) // UiQueueAndDirty
        && g.Window(layout,kModeSwitch+0x3a7, 170, 0x65b8af548c5b77f1ull, 0x2b9c84b58f0bbb2eull) // UiModeCache
        && g.Window(layout,kModeSwitch+0x6f5, 45, 0xc94f04c586dcacf1ull, 0x9edfdaedc550ce2cull) // UiModeCommit
        && g.Code(kModeSwitch+0x8f8, 70, 0x77d365b92ab6ca13ull) // UiModePublish
        && g.Window(layout,kCompareTargetCtor, 102, 0x08ddc48b48b687e5ull, 0xf5826a24ef636de4ull) // CompareTargetCtor
        ;
}

template<class R> bool VerifyTraversal(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
    const auto layout=g.MotionLayout();
    if (layout==Layout::Unknown) return false;
    const auto dispatch=g.Relative(kGroundedDispatchRelay,1,0xe9);
    const auto reset=g.Pointer(kAxiomVtable,0x20);
    const size_t solveLength=layout==Layout::ReaderLiteral ? 1702 : 1697;
    uint32_t table{};
    if (g.Pointer(kAxiomVtable,0x108)!=kAxiomComponentUpdate ||
        g.Pointer(kGroundTable,0xa8)!=kGroundedDispatchRelay ||
        !dispatch || !reader.Get(base+dispatch+0x4d,table) ||
        !Image(base,base+table,28,false) ||
        !reset || g.Relative(reset+0x2e4,1,0xe8)!=kCatchStateClear ||
        g.Relative(kAxiomClearLane+0x564,1,0xe8)!=kCatchStateClear ||
        kAxiomDelay!=kAxiomUpdateLane+0x18c ||
        !g.template Operand<uint32_t>(kAxiomUpdateLane+0xdf,kAxiomLaneStride) ||
        !g.template Operand<uint32_t>(kAxiomUpdateLane+0x2d7,kAxiomLane) ||
        !g.template Operand<uint8_t>(kGroundedPredicate+3,kActorParts) ||
        !g.template Operand<uint8_t>(kGroundedPredicate+7,kPartsController) ||
        !g.template Operand<uint32_t>(kGroundedPredicate+0xb,kControlMovement) ||
        !g.template Operand<uint8_t>(kGroundedPredicate+0x12,kMovementPhysics) ||
        !g.template Operand<uint32_t>(kStepper+0x1fa,kContactFrameBody) ||
        g.Relative(kMotionBodyChain+0x36b,1,0xe8)!=kMotionRootChain ||
        g.Relative(kMotionRootChain+0x530,1,0xe8)!=kDispatchSolveMode ||
        g.Relative(kDispatchSolveMode+0x1b4,1,0xe8)!=kContactDispatch ||
        g.Relative(kStepper+0x298,1,0xe8)!=kLocomotion) return false;
    for (auto offset:{0x4b7,0x9cd,0xee9,0x131b})
        if (g.Relative(kContactDispatch+offset,1,0xe8)!=kStepper) return false;
    for(unsigned i=0;i<7;i++) {
        uint32_t dest{};
        if (!reader.Get(base+table+4*i,dest) || dest!=dispatch+(i==4?0x56:0x62)) return false;
    }
    return
        g.Window(layout,kAxiomComponentUpdate, 409, 0x20077851a37a4576ull, 0x2c4014539d32160eull) // AxiomComponentUpdate
        && g.Window(layout,reset, 1187, 0x6eb98e61da9ac38eull, 0x921cbc8b9ff0f269ull) // AxiomComponentReset
        && g.Window(layout,kAxiomUpdateLane, 1175, 0x06eb63d7b186d857ull, 0x1caa37149b4cbb07ull, true) // AxiomUpdateLane
        && g.Window(layout,kAxiomClearLane, 1963, 0x776c8336f010ef9cull, 0x5f79956d275d6300ull) // AxiomClearLane
        && g.Window(layout,kCatchStateClear, 413, 0xbb6fcbc6545990eeull, 0x2833f116710f468bull) // CatchStateClear
        && g.Code(kGroundedPredicate, 84, 0xd3dbacff11f581e1ull) // GroundedPredicate
        && g.Window(layout,kGroundedDispatchRelay, 5, 0xefe2bff62df8cc04ull, 0xd0d45bef4cd22c3bull) // GroundedDispatchRelay
        && g.Window(layout,dispatch, 120, 0xe5aad1f49956771eull, 0x2ed04e0b11b5c6a5ull) // GroundedDispatch
        && g.Window(layout,kStepper, 4225, 0xbba2b52b2e455b58ull, 0xbc6fe1525caae5e3ull) // ContactStep
        && g.Window(layout,kDispatchSolveMode, solveLength, 0xef4d25f6ea9e5dcfull, 0x9958a905f480733cull) // DispatchSolveMode
        && g.Window(layout,kContactDispatch, 5046, 0x1b4a1d8e15c38c8cull, 0x14843c8b11b914e4ull) // ContactDispatch
        && g.Window(layout,kMotionBodyChain, 939, 0x1c4e67f889ccf142ull, 0xe15774f92adf3b4dull) // MotionBodyChain
        && g.Window(layout,kMotionRootChain, 2567, 0x7edb5c9666b275ceull, 0xe8cb98dbd6b56280ull) // MotionRootChain
        && g.Code(kMotionDestination, 7, 0x77e850d4b71f9c3bull) // MotionDestination
        ;
}

template<class R> bool VerifyPalm(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
    const auto layout=g.MotionLayout();
    if (layout==Layout::Unknown) return false;
    const auto relay=g.Relative(kActionPackageDecode+0x30a,1,0xe8);
    return relay && kFirstCall==kNativeCollector+0x205 && kSecondCall==kNativeCollector+0x9da
        && g.Relative(kActionPackageDecode+0x2ef,1,0xe8)==kRecordDecode
        && g.Relative(kActionPackageDecode+0x5ec,1,0xe8)==kActionMetadataDecode
        && g.Relative(kNativeJumpGate+0x144,1,0xe8)==kNativeJumpVector
        && g.Relative(kPublisher+0x166,1,0xe8)==kNativeJumpVector
        && g.Window(layout,kNativeJumpGate, 686, 0xba023cb92f8bee2eull, 0x1d0e02c4ab2871bdull) // NativeJumpGate
        && g.Window(layout,kNativeJumpVector, 216, 0xdb0a251839d7ffe2ull, 0xdab066b55b76d95dull) // NativeJumpVector
        && g.Window(layout,kPublisher+7, 2028, 0x419c9629808db1afull, 0xd6fd624df6a33b7full) // NativePublisher
        && g.Window(layout,kNativeCollector, 3152, 0xae05dac6a69710c9ull, 0x37dd1dcce7716de6ull) // NativeCollector
        && g.Window(layout,kEffectiveActionSlot, 376, 0x6938525163393e24ull, 0x4872807454f68359ull) // EffectiveActionSlot
        && g.Window(layout,kRecordClipResolver, 407, 0x3bf96956089223c8ull, 0x1ddeb6f00402a7f4ull) // RecordClipResolver
        && g.Window(layout,kRecordDecode, 1059, 0x820741694e09223dull, 0x30c3c1f9cbf7af2aull) // RecordDecode
        && g.Window(layout,kActionPackageDecode, 2419, 0x30db958f0aa284f8ull, 0x385963babe9dec46ull) // ActionPackageDecode
        && g.Window(layout,kActionMetadataDecode+0x122, 1565, 0xf54223d324765a0aull, 0x87ae9008c012cbebull) // ActionMetadataDecode
        && g.Window(layout,g.Relative(relay,1,0xe9), 33, 0x439223339ca2b1b4ull, 0x433ce3b8fffe7ac4ull) // RecordAppend
        && g.Window(layout,kModeSwitch, 2561, 0xaa2c2928db05eb2cull, 0xe7b75101171e11bdull) // NativeModeSwitch
        && g.Window(layout,relay, 5, 0x57012369a404edb2ull, 0x7621a059447de5fdull) // RecordAppendRelay
        ;
}
}
