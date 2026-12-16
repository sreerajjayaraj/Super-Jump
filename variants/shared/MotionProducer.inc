#pragma once

// Capture the owners independently from their readiness flags. A transition
// between the final probe and enable invalidates the entire setup.
struct MovementOwners {
    uintptr_t menu, angels, flyer;
    bool operator==(const MovementOwners&) const = default;
};
static MovementOwners ObserveOwners() {
    return {reinterpret_cast<uintptr_t>(GetModuleHandleW(L"DesertLinkModMenu.asi")),
            superjump::classic::AngelsAndDemonsModule(), FreedomFlyerModule()};
}

static bool MotionSiteMatches(const uint8_t* site) {
    return !memcmp(site-sizeof(MOTION_PRODUCER),MOTION_PRODUCER,sizeof(MOTION_PRODUCER)) &&
           !memcmp(site,kMotionEntry.data(),kMotionEntry.size()) &&
           !memcmp(site+0x40,kMotionBranchTarget.data(),kMotionBranchTarget.size());
}

static bool IsProducerContract(const uint8_t* site) {
    const auto base=g_bossProfile.base;
    const auto target=reinterpret_cast<uintptr_t>(site);
    const auto game=reinterpret_cast<HMODULE>(base);
    return target==reinterpret_cast<uintptr_t>(g_hookSite) &&
           superjump::host::IsGameCode(game,target-sizeof(MOTION_PRODUCER),
               sizeof(MOTION_PRODUCER)+0x40+kMotionBranchTarget.size()) &&
           MotionSiteMatches(site) &&
           superjump::classic::DeltaReady({nullptr,ReadBossMemory},g_bossProfile,g_menuOwner.Load(),
               false,FreedomFlyerModule()) &&
           (!g_bossProfile.current_layout ||
            (target-base==superjump::current_game::kMotion &&
             superjump::current_game::kDelta-superjump::current_game::kMotion==0x26C &&
             superjump::current_game::VerifyBoss(superjump::boss::Reader{nullptr,ReadBossMemory},base) &&
             superjump::classic::LocomotionReady({nullptr,ReadBossMemory},g_bossProfile,g_menuOwner.Load(),superjump::menu60::PrivateExecutable,superjump::classic::AngelsAndDemonsModule()) &&
             superjump::classic::TraversalReady({nullptr,ReadBossMemory},g_bossProfile,g_menuOwner.Load(),superjump::menu60::PrivateExecutable,superjump::classic::AngelsAndDemonsModule())));
}

static void OnMotionFrame(safetyhook::Context& ctx) {
    if (!g_ready.load(std::memory_order_acquire) || !ctx.rbx || ctx.rbx!=g_currentFrameBody.load(std::memory_order_acquire)
        || ctx.r13!=ctx.rbx+0x90) return;

    const auto saved=GetLastError();
    const auto mxcsr=_mm_getcsr();
    ConsumeBoostFrame(ctx.xmm6.f32,ctx.rbx,ctx.r13);
    _mm_setcsr(mxcsr);
    SetLastError(saved);
}

static bool MotionTrampolineMatches(const safetyhook::MidHook& hook, uintptr_t site) {
    const auto& original=hook.original_bytes();
    if (original.size()!=kMotionEntry.size() ||
        !std::equal(original.begin(),original.end(),kMotionEntry.begin())) return false;

    // SafetyHook widens the relocated JE and replays the fallthrough movaps.
    const auto address=hook.owned_trampoline_address();
    uint8_t code[14]{};
    if (!address || !ReadBossMemory(nullptr,address,code,sizeof(code))) return false;
    int32_t taken=0,resume=0;
    memcpy(&taken,code+2,sizeof(taken));
    memcpy(&resume,code+10,sizeof(resume));
    return code[0]==0x0F && code[1]==0x84 &&
           address+6+taken==site+0x40 &&
           !memcmp(code+6,kMotionEntry.data()+2,3) && code[9]==0xE9 &&
           address+14+resume==site+kMotionEntry.size();
}

static bool OwnsProducerPatch() {
    if (!g_motionHook || g_motionHook->target()!=g_hookSite) return false;
    const auto site=reinterpret_cast<uintptr_t>(g_hookSite);
    std::array<uint8_t,5> patch{};
    std::array<uint8_t,14> relay{};
    if (!ReadBossMemory(nullptr,site,patch.data(),patch.size()) || patch[0]!=0xE9) return false;
    int32_t disp{};
    memcpy(&disp,patch.data()+1,4);
    const auto target=site+5+disp;
    if (target!=g_motionHook->owned_trampoline_address()+14 ||
        !ReadBossMemory(nullptr,target,relay.data(),relay.size()) ||
        memcmp(relay.data(),"\xff\x25\0\0\0\0",6)) return false;
    uintptr_t stub{};
    memcpy(&stub,relay.data()+6,sizeof(stub));
    return stub==g_motionHook->owned_stub_address();
}
static bool MotionOwned() {
#ifdef SUPERJUMP_TESTING
    if (!g_motionHook) return true;
#endif
    return g_ready.load(std::memory_order_acquire) && OwnsProducerPatch();
}
static bool InstallHook() {
    const auto owners=ObserveOwners();
    if (owners.menu!=g_menuOwner.Load().module || g_motionHook || !IsProducerContract(g_hookSite) || !EnsureOwnPinned()) return false;
    auto prepared=safetyhook::MidHook::create(g_hookSite,OnMotionFrame,safetyhook::MidHook::StartDisabled);
    if (!prepared) {
        LogFmt("ERROR: motion SafetyHook preparation refused (%u)",unsigned(prepared.error().type));
        return false;
    }
    if (!MotionTrampolineMatches(*prepared,reinterpret_cast<uintptr_t>(g_hookSite)) ||
        !IsProducerContract(g_hookSite)) {
        Log("ERROR: motion SafetyHook branch contract refused");
        return false;
    }
    auto* hook=new(std::nothrow) safetyhook::MidHook(std::move(*prepared));
    if (!hook) return false;
    // Keep the hook alive for the process even if publication is interrupted.
    g_motionHook=hook;
    if (GetModuleHandleW(L"SJNativeMotionTrace.asi") || !IsProducerContract(g_hookSite) ||
        owners!=ObserveOwners() || !hook->enable()) return false;
    if (!OwnsProducerPatch()) {
        Log("ERROR: unverified motion relay left inert"); return false;
    }
    LogFmt("motion SafetyHook installed in CrimsonDesert.exe at +%X",static_cast<unsigned>(reinterpret_cast<uintptr_t>(g_hookSite)-g_bossProfile.base));
    return true;
}
