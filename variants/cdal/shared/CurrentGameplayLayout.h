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
    bool Code(uintptr_t at,size_t len,uint64_t expected,bool axiom=false) const {
        if (!at || !Image(base,base+at,len,true)) return false;
        std::array<uint8_t,256> block{};
        uint64_t digest=14695981039346656037ull;
        for (size_t offset=0;offset<len;) {
            const auto n=(std::min)(len-offset,block.size());
            if (!r.Bytes(base+at+offset,block.data(),n)) return false;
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
        return digest==expected;
    }
};
template<class R> bool VerifyBoss(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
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
    const auto uidWriter=g.Relative(writer,1,0xe9);
    const auto opponentRelay=g.Relative(kBossCheck+0xb7,1,0xe8);
    const auto mask=g.Relative(uidWriter+5,2);
    uint32_t value{};
    if (!mask || !reader.Get(base+mask,value) || value!=0x57e4c0a1u ||
        g.Pointer(kManager,0x28)!=kManagerLookup ||
        g.Relative(kManagerLookup+0x11c,1,0xe8)!=kRegistry ||
        g.Relative(kCharacterTransfer+0x260,1,0xe8)!=kCharacterInfoLookup ||
        g.Relative(userAcquire,1,0xe9)!=g.Relative(acquire+4,1,0xe9) ||
        g.Relative(kAxiomComponentUpdate+0x1c,3)!=kActorRoot ||
        g.Relative(kBossCheck+0x3b,1,0xe8)!=kBossEligibilityAndActorTypeTable ||
        g.Relative(kBossEligibilityAndActorTypeTable+0x5f,1,0xe9)!=kBossEngagement ||
        g.Relative(kBossCheck+0x137,3)!=kCharacterInfo ||
        g.Relative(kBossCheck+0x13e,1,0xe8)!=kCharacterInfoLookup) return false;
    uint32_t rosterOperand{};
    if (!reader.Get(base+kActorPhase+0x32a,rosterOperand) || rosterOperand!=kRosterArray) return false;
    return
        g.Code(kAxiomComponentUpdate+0x1c, 67, 0x125573dc403bc582ull) // WorldRootAndControl
        && g.Code((kActorPhase+0x323), 15, 0x3d14145958ffd66aull) // RosterUse
        && g.Code(kDefaultActorAndAcquire, 140, 0xe9856c114275f04dull) // DefaultActorAndAcquire
        && g.Code((kManagerLookup+0x5b), 14, 0xd46dde1b56a115a4ull) // ActorUidType
        && g.Code((kManagerLookup+0x116), 57, 0xe41fe4fae9bf86c1ull) // FindActorAndAcquire
        && g.Code(kRegistry, 125, 0x6c7a19ea64a20cf3ull) // Registry
        && g.Code(kBossEligibilityAndActorTypeTable, 132, 0x183b8d37b6823015ull) // BossEligibilityAndActorTypeTable
        && g.Code(kBossEngagement, 142, 0x7eb731518058d128ull) // BossEngagement
        && g.Code(select, 3, 0x62941518298855c4ull) // UserSelector
        && g.Code(kGeneralSelector, 23, 0x157b62fe583616b3ull) // GeneralSelector
        && g.Code(kBossCheck, 479, 0xfc423766cf69f473ull) // BossCheck
        && g.Code(opponentRelay, 5, 0x27636dde7b4f6d9cull) // OpponentListsRelay
        && g.Code(g.Relative(opponentRelay,1,0xe9), 204, 0x75885e01197f799cull) // OpponentLists
        && g.Code(kCharacterInfoLookup, 327, 0xe9e9cbb39888b8d8ull) // CharacterInfoLookup
        && g.Code((kCharacterTransfer+0x260), 28, 0xda2f40214c98fd16ull) // CharacterKeyReader
        && g.Code(userAcquire, 5, 0x0d522bb471a83dbaull) // UserAcquireRelay
        && g.Code(acquire, 9, 0xe7a6c7d0533395b9ull) // ActorAcquireRelay
        && g.Code(g.Relative(userAcquire,1,0xe9), 211, 0xf23a97fb2ffc2da7ull) // ActorAcquire
        && g.Code(uid, 5, 0x7d181c041a6a7e7bull) // UidNativeRelay
        && g.Code(g.Relative(uid,1,0xe9), 12, 0x29d10f7806d07842ull) // UidNative
        && g.Code(writer, 5, 0x2b4c686aad6b023cull) // UidWriterRelay
        && g.Code(uidWriter, 24, 0xa9268e03d5f0fbd6ull) // UidWriter
        && g.Code(kModeSwitch+0x44, 148, 0x3edd8027eb90a9a2ull) // UiModeSelect
        && g.Code(kModeSwitch+0x222, 102, 0xaceff3416f44c79eull) // UiQueueAndDirty
        && g.Code(kModeSwitch+0x3a7, 170, 0x65b8af548c5b77f1ull) // UiModeCache
        && g.Code(kModeSwitch+0x6f5, 45, 0xc94f04c586dcacf1ull) // UiModeCommit
        && g.Code(kModeSwitch+0x8f8, 70, 0x77d365b92ab6ca13ull) // UiModePublish
        && g.Code(kCompareTargetCtor, 102, 0x08ddc48b48b687e5ull) // CompareTargetCtor
        ;
}

template<class R> bool VerifyTraversal(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
    const auto dispatch=g.Relative(kGroundedDispatchRelay,1,0xe9);
    uint32_t table{};
    if (g.Pointer(kAxiomVtable,0x108)!=kAxiomComponentUpdate ||
        g.Pointer(kGroundTable,0xa8)!=kGroundedDispatchRelay ||
        !dispatch || !reader.Get(base+dispatch+0x4d,table) ||
        !Image(base,base+table,28,false) ||
        kAxiomDelay!=kAxiomUpdateLane+0x18c ||
        g.Relative(kStepper+0x298,1,0xe8)!=kLocomotion) return false;
    for(unsigned i=0;i<7;i++) {
        uint32_t dest{};
        if (!reader.Get(base+table+4*i,dest) || dest!=dispatch+(i==4?0x56:0x62)) return false;
    }
    return
        g.Code(kAxiomComponentUpdate, 409, 0x20077851a37a4576ull) // AxiomComponentUpdate
        && g.Code(g.Pointer(kAxiomVtable,0x20), 1187, 0x6eb98e61da9ac38eull) // AxiomComponentReset
        && g.Code(kAxiomUpdateLane, 1175, 0x06eb63d7b186d857ull, true) // AxiomUpdateLane
        && g.Code(kAxiomClearLane, 1963, 0x776c8336f010ef9cull) // AxiomClearLane
        && g.Code(kCatchStateClear, 413, 0xbb6fcbc6545990eeull) // CatchStateClear
        && g.Code(kGroundedPredicate, 84, 0xd3dbacff11f581e1ull) // GroundedPredicate
        && g.Code(kGroundedDispatchRelay, 5, 0xefe2bff62df8cc04ull) // GroundedDispatchRelay
        && g.Code(dispatch, 120, 0xe5aad1f49956771eull) // GroundedDispatch
        && g.Code(kStepper, 4225, 0xbba2b52b2e455b58ull) // ContactStep
        && g.Code(kDispatchSolveMode, 1697, 0xef4d25f6ea9e5dcfull) // DispatchSolveMode
        && g.Code(kContactDispatch, 5046, 0x1b4a1d8e15c38c8cull) // ContactDispatch
        && g.Code(kMotionBodyChain, 939, 0x1c4e67f889ccf142ull) // MotionBodyChain
        && g.Code(kMotionRootChain, 2567, 0x7edb5c9666b275ceull) // MotionRootChain
        && g.Code(kMotionDestination, 7, 0x77e850d4b71f9c3bull) // MotionDestination
        ;
}

template<class R> bool VerifyPalm(const R& reader,uintptr_t base) {
    const Graph<R> g{reader,base};
    auto relay=g.Relative(kActionPackageDecode+0x30a,1,0xe8);
    return
        g.Relative(kActionPackageDecode+0x5ec,1,0xe8)==kActionMetadataDecode
        && g.Relative(kNativeJumpGate+0x144,1,0xe8)==kNativeJumpVector
        && g.Relative(kPublisher+0x166,1,0xe8)==kNativeJumpVector
        && g.Code(kNativeJumpGate, 686, 0xba023cb92f8bee2eull) // NativeJumpGate
        && g.Code(kNativeJumpVector, 216, 0xdb0a251839d7ffe2ull) // NativeJumpVector
        && g.Code(kPublisher+7, 2028, 0x419c9629808db1afull) // NativePublisher
        && g.Code(kNativeCollector, 3152, 0xae05dac6a69710c9ull) // NativeCollector
        && g.Code(kEffectiveActionSlot, 376, 0x6938525163393e24ull) // EffectiveActionSlot
        && g.Code(kRecordClipResolver, 407, 0x3bf96956089223c8ull) // RecordClipResolver
        && g.Code(kRecordDecode, 1059, 0x820741694e09223dull) // RecordDecode
        && g.Code(kActionPackageDecode, 2419, 0x30db958f0aa284f8ull) // ActionPackageDecode
        && g.Code(kActionMetadataDecode+0x122, 1565, 0xf54223d324765a0aull) // ActionMetadataDecode
        && g.Code(g.Relative(relay,1,0xe9), 33, 0x439223339ca2b1b4ull) // RecordAppend
        && g.Code(kModeSwitch, 2561, 0xaa2c2928db05eb2cull) // NativeModeSwitch
        && g.Code(relay, 5, 0x57012369a404edb2ull) // RecordAppendRelay
        ;
}
}
