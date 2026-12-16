// Super Jump for Crimson Desert.
// Publishes a pre-collision producer, preserving the Menu's downstream DELTA.

#define WIN32_LEAN_AND_MEAN
#include "SuperJumpBossNativeProfile.h"
#include "SuperJumpContextGuard.h"
#include <windows.h>
#include <array>
#include <xinput.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <atomic>
#include <thread>
#include <fstream>
#include <string>

#include "SuperJumpHookPolicy.h"
#include "SuperJumpInputPolicy.h"
#include "SuperJumpGameDoubleJumpPolicy.h"
#include "SuperJumpAxiomGuardPolicy.h"
#include "SuperJumpTraversalNativeProfile.h"
#include "../../shared/MovementStartup.h"
#include "KeypressStartup.h"
#include "safetyhook/mid_hook.hpp"
#include <xmmintrin.h>
#include <bit>
#include <new>
static bool g_nativeMovementChecksReady=false;
#include "SuperJumpHostPolicy.h"
#include "SuperJumpActivationPolicy.h"

#include "../../shared/ForegroundInput.inc"

using GetCursorInfoFn = BOOL (WINAPI*)(PCURSORINFO);
static GetCursorInfoFn ResolveGetCursorInfo() {
    static HMODULE user32 = GetModuleHandleW(L"user32.dll");
    static GetCursorInfoFn fn = user32
        ? (GetCursorInfoFn)GetProcAddress(user32, "GetCursorInfo")
        : nullptr;
    return fn;
}


static float    g_boostY            = 40.0f;
static int      g_boostFrames       = 5;
static float    g_stationaryThresh  = 0.04f;   // legacy v1.2 (delta-based, no longer used)
static float    g_velThresh         = 0.3f;    // v1.3: horizontal velocity gate (m/s)
static bool     g_requireStationary = true;
static int      g_hotkeyMod         = VK_SHIFT;
static int      g_hotkeyMod2        = 0x43;   // 'C'  (set to 0 to disable second modifier)
static int      g_hotkeyKey         = VK_SPACE;
// XInput binding: LB (0x0100) modifier + A (0x1000) trigger.
// Controller activation requires a clean intentional hold. Short interaction
// taps and follow-up menu/navigation buttons start a temporary lockout.
static uint16_t g_xiBtn             = 0x1000;  // A button
static uint16_t g_xiMod             = 0x0100;  // LB modifier
static int      g_controllerHoldMs  = 1500;
static int      g_controllerLockoutMs = 4000;
static int      g_controllerIdleMs  = 500;
static int      g_initDelayMs       = 3000;
static bool     g_inputDiagnostics   = true;
static bool     g_blockCursorUi     = true;
static std::atomic<bool> g_enabled{true};
static bool     g_animCrouch        = true;
static int      g_crouchKey         = VK_CONTROL;
static int      g_crouchDurationMs  = 120;
static int      g_triggerMode       = 0;      // Keypress only
static int      g_jumpKey           = VK_SPACE;
static uint16_t g_xiJumpBtn         = 0x4000; // XInput X button, PlayStation Square via Xbox mapping
static int      g_doubleJumpWindowMs = 900;
static int      g_doubleJumpFireDelayMs = 0;
static int      g_doubleJumpCooldownMs = 900;
static bool     g_requireAirborneSecondPress = true;
static bool     g_requireGroundedFirstPress = true;
static float    g_airborneDeltaYMin = 0.015f;
static int      g_firstPressAirborneGraceMs = 250;
static float    g_gameJumpImpulseY  = 0.20f;
static float    g_gameJumpResetY    = 0.05f;
static int      g_gameDoubleJumpMinMs = 80;
static int      g_gameDoubleJumpMaxMs = 900;
static bool     g_axiomGuardEnabled = true;
static int      g_axiomKey          = VK_TAB;
static uint16_t g_xiAxiomButton     = XINPUT_GAMEPAD_LEFT_THUMB;
static uint16_t g_xiAxiomExcludeButtons = XINPUT_GAMEPAD_RIGHT_THUMB;
static int      g_axiomActivationHoldMs = 120;
static int      g_axiomLatchTimeoutMs = 12000;
static int      g_axiomFirstJumpWindowMs = 1500;





#include "../../shared/MotionProducerLocator.h"
static constexpr auto& MOTION_PRODUCER = superjump::motion::kPrelude;
static constexpr auto& kMotionEntry = superjump::motion::kEntry;
static constexpr auto& kMotionBranchTarget = superjump::motion::kBranchTarget;
struct Vec4f { float x, y, z, w; };
alignas(16) static volatile Vec4f    g_lastDelta      = {};
static volatile LONG g_boostRemaining = 0;
static LONG FramesLeft() {
    return InterlockedCompareExchange(&g_boostRemaining,0,0);
}
static std::atomic<const char*> g_stopReason{"idle"};
static void StopDelivery(const char* reason) {
    if (FramesLeft() > 0) {
        g_stopReason.store(reason,std::memory_order_release);
        InterlockedExchange(&g_boostRemaining,0);
    }
}
// The worker publishes context through InterlockedExchange.
static volatile LONG g_contextBlocked = 1;
static superjump::boss::Profile g_bossProfile{};

static SRWLOCK g_eligibilityLock=SRWLOCK_INIT;
static superjump::traversal::Epoch g_traversalEpoch{};
static superjump::traversal::Epoch g_queuedEpoch{};
static LONG g_queuedGeneration=0;
// Only a successful, revalidated write extends the per-frame timeout.
static constexpr ULONGLONG kFrameWaitMs=250;
static ULONGLONG g_nextDeadline=0;
static bool g_queuedAirOnly=false;
static std::atomic<unsigned> g_deferredFrames{};
struct DeliveryReport {
    unsigned id=0, requested=0, deliveredStart=0, deferredStart=0;
    ULONGLONG start=0;
    const char* trigger="fixture";
};
static DeliveryReport g_report{}; // Worker only. No file I/O on the physics thread.
static uintptr_t g_deltaBody=0;
static LONG g_deltaGeneration=0;
static ULONGLONG g_deltaAt=0;
static std::atomic<unsigned> g_observationOverlaps{}, g_deliveryOverlaps{};
static std::atomic<const char*> g_lastBlock{"startup"};
static std::atomic<uintptr_t> g_currentFrameBody{0};
static bool g_traversalProfileValid=false;
static volatile LONG g_cancelGeneration=0;
static volatile LONG g_epochInvalidateRequested=0;
static HANDLE g_variantMutex=nullptr;
#ifdef SUPERJUMP_TESTING
static superjump::boss::Reader g_testGuardReader{};
#endif
static bool AcquireVariantLease() {
    wchar_t name[96]{};
    swprintf_s(name,L"Local\\CrimsonDesert.SuperJump.NormalVariants.%lu",GetCurrentProcessId());
    SetLastError(ERROR_SUCCESS);
    HANDLE lease=CreateMutexW(nullptr,FALSE,name);
    if(!lease)return false;
    if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(lease);return false;}
    g_variantMutex=lease;return true;
}
static void ConsumeBoostFrame(float* delta,uintptr_t nativeBody,uintptr_t nativeDestination);
static std::atomic<uint32_t> g_boostYBits{0};

static uint8_t* g_hookSite = nullptr;
static safetyhook::MidHook* g_motionHook = nullptr;
[[maybe_unused]] static bool g_startedInGame = false;
static std::atomic<bool> g_ready{};
static std::atomic<unsigned> g_delivered{}, g_lastAppliedBits{};
static superjump::menu60::PublishedProvider g_menuOwner{};
static std::atomic<bool> g_ownPinned{false};
static HMODULE g_ownModule=nullptr;
using OwnPinApi=BOOL(WINAPI*)(DWORD,LPCWSTR,HMODULE*);
#ifdef SUPERJUMP_TESTING
static OwnPinApi g_testOwnPinApi=nullptr;
static int g_testHostAcceptance=-1;
[[maybe_unused]] static void SetOwnPinApiForTests(OwnPinApi fn){g_testOwnPinApi=fn;g_ownPinned.store(false);g_ownModule=nullptr;}
#endif
static bool EnsureOwnPinned(){
 if(g_ownPinned.load(std::memory_order_acquire))return true;
 const auto address=reinterpret_cast<LPCWSTR>(&EnsureOwnPinned);
 HMODULE actual=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,address,&actual)||!actual||(g_ownModule&&actual!=g_ownModule))return false;
 HMODULE pinned=nullptr;
 OwnPinApi pin=GetModuleHandleExW;
#ifdef SUPERJUMP_TESTING
 if(g_testOwnPinApi)pin=g_testOwnPinApi;
#endif
 if(!pin(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,address,&pinned)||pinned!=actual)return false;
 g_ownPinned.store(true,std::memory_order_release);return true;
}

static std::ofstream g_log;
static void Log(const char* msg) {
    if (g_log.is_open()) { g_log << "SuperJump: " << msg << "\n"; g_log.flush(); }
}
static void LogFmt(const char* fmt, ...) {
    char buf[512]; va_list ap; va_start(ap,fmt); vsnprintf(buf,512,fmt,ap); va_end(ap); Log(buf);
}

static ULONGLONG g_workerStart=0;
static void StartupStage(const char* name) {
    LogFmt("startup stage=%s worker_ms=%llu",name,GetTickCount64()-g_workerStart);
}

static bool IsCrimsonDesertProcess() {
#ifdef SUPERJUMP_TESTING
    if(g_testHostAcceptance>=0)return g_testHostAcceptance!=0;
#endif
    return superjump::host::GameExecutable()!=nullptr;
}

static uintptr_t FreedomFlyerModule() {
    const auto asi=GetModuleHandleW(L"FreedomFlyer.asi");
    const auto dll=GetModuleHandleW(L"FreedomFlyer.dll");
    if (asi && dll && asi!=dll) return UINTPTR_MAX;
    return reinterpret_cast<uintptr_t>(asi?asi:dll);
}

static std::string g_iniPath;
// The keypress alternative owns this matching-stem INI exclusively. If it is
// absent, the existing reader uses built-in defaults; no shared file is read.
static void SetKeypressIniDirectory(const std::string& dir) {
    g_iniPath = dir + "SuperJump_Keypress.ini";
}
static float IniFloat(const char* k, float d) {
    char b[64]={}; GetPrivateProfileStringA("SuperJump",k,"",b,64,g_iniPath.c_str());
    return b[0]?(float)atof(b):d;
}
static int IniInt(const char* k, int d) {
    return GetPrivateProfileIntA("SuperJump",k,d,g_iniPath.c_str());
}
static void LoadConfig() {
    const float boost=IniFloat("BoostY",40.0f);
    if(std::isfinite(boost) && boost>0) g_boostY=boost;
    g_boostFrames       = IniInt  ("BoostFrames",      5);
    g_stationaryThresh  = IniFloat("StationaryThresh", 0.04f);
    g_velThresh         = IniFloat("VelThresh",        0.3f);
    g_requireStationary = !!IniInt("RequireStationary",1);
    g_hotkeyMod         = IniInt  ("HotkeyMod",        VK_SHIFT);
    g_hotkeyMod2        = IniInt  ("HotkeyMod2",       0x43);
    g_hotkeyKey         = IniInt  ("HotkeyKey",        VK_SPACE);
    g_xiBtn             = (uint16_t)IniInt("ControllerButton",   0x1000);
    g_xiMod             = (uint16_t)IniInt("ControllerModifier", 0x0100);
    g_controllerHoldMs  = IniInt  ("ControllerHoldMs", 1500);
    g_controllerLockoutMs = IniInt("ControllerInteractionLockoutMs", 4000);
    g_controllerIdleMs  = IniInt  ("ControllerIdleMs", 500);
    g_initDelayMs       = IniInt  ("InitDelayMs",      3000);
    g_inputDiagnostics  = !!IniInt("InputDiagnostics", 1);
    g_blockCursorUi     = !!IniInt("BlockContextUi",
                                   IniInt("ControllerBlockCursorUi", 1));
    g_enabled           = !!IniInt("Enabled",          1);
    g_animCrouch        = !!IniInt("AnimCrouch",       1);
    g_crouchKey         = IniInt  ("CrouchKey",        VK_CONTROL);
    g_crouchDurationMs  = IniInt  ("CrouchDurationMs", 120);
    // Keep this parallel build mode-isolated. Double-jump settings from an
    // older INI must never change the keypress edition's trigger contract.
    g_triggerMode = 0;
    g_jumpKey           = IniInt  ("JumpKey",           VK_SPACE);
    g_xiJumpBtn         = (uint16_t)IniInt("ControllerJumpButton", 0x4000);
    g_doubleJumpWindowMs = IniInt ("DoubleJumpWindowMs", 900);
    g_doubleJumpFireDelayMs = IniInt("DoubleJumpFireDelayMs", 0);
    g_doubleJumpCooldownMs = IniInt("DoubleJumpCooldownMs", 900);
    g_requireAirborneSecondPress = !!IniInt("RequireAirborneSecondPress", 1);
    g_requireGroundedFirstPress = !!IniInt("RequireGroundedFirstPress", 1);
    g_airborneDeltaYMin = IniFloat("AirborneDeltaYMin", 0.015f);
    g_firstPressAirborneGraceMs = IniInt("FirstPressAirborneGraceMs", 250);
    g_gameJumpImpulseY  = IniFloat("GameJumpImpulseY", 0.20f);
    g_gameJumpResetY    = IniFloat("GameJumpResetY", 0.05f);
    g_gameDoubleJumpMinMs = IniInt("GameDoubleJumpMinMs", 80);
    g_gameDoubleJumpMaxMs = IniInt("GameDoubleJumpMaxMs", 900);
    g_axiomGuardEnabled = !!IniInt("AxiomGuardEnabled", 1);
    g_axiomKey          = IniInt("AxiomKey", VK_TAB);
    g_xiAxiomButton     = static_cast<uint16_t>(
        IniInt("ControllerAxiomButton", XINPUT_GAMEPAD_LEFT_THUMB));
    g_xiAxiomExcludeButtons = static_cast<uint16_t>(
        IniInt("ControllerAxiomExcludeButtons", XINPUT_GAMEPAD_RIGHT_THUMB));
    g_axiomActivationHoldMs = IniInt("AxiomActivationHoldMs", 120);
    g_axiomLatchTimeoutMs = IniInt("AxiomLatchTimeoutMs", 12000);
    g_axiomFirstJumpWindowMs = IniInt("AxiomFirstJumpWindowMs", 1500);

}

static uint8_t* GetGameBase() {
    return reinterpret_cast<uint8_t*>(superjump::host::GameExecutable());
}

static bool ReadBossMemory(void*,uintptr_t,void*,size_t);
#include "../../shared/MotionProducer.inc"

static void SimulateCrouch(UINT key, DWORD duration) {
    const auto foreground=ReadForegroundWindow();
    if (!foreground.focused) return;
    const auto gameWindow=reinterpret_cast<HWND>(foreground.window);
    const auto scan=static_cast<LPARAM>(MapVirtualKeyW(key,MAPVK_VK_TO_VSC)&0xff)<<16;
    const auto message=scan|1;
    if (GetForegroundWindow()!=gameWindow || !PostMessageW(gameWindow,WM_KEYDOWN,key,message)) return;
    Sleep(duration);
    if (DWORD owner=0; GetWindowThreadProcessId(gameWindow,&owner) && owner==GetCurrentProcessId())
        PostMessageW(gameWindow,WM_KEYUP,key,message | (static_cast<LPARAM>(3)<<30));
}

static bool CursorVisibleDiagnostic() {
    auto getCursorInfo=ResolveGetCursorInfo();if(!getCursorInfo)return false;
    CURSORINFO ci{};ci.cbSize=sizeof(ci);return getCursorInfo(&ci)&&(ci.flags&CURSOR_SHOWING);
}
static bool ReadBossMemory(void*,uintptr_t address,void* out,size_t size) {
    __try { memcpy(out,reinterpret_cast<const void*>(address),size);return true; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// Loader and file checks run only on the worker. The callback reads verified
// Menu state under its existing nonblocking guard.
static void PollMenuOwner() {
    const auto previous=g_menuOwner.Load();
    const auto current=GetModuleHandleW(L"DesertLinkModMenu.asi");
    if (previous && previous.module==reinterpret_cast<uintptr_t>(current)) return;
    if (!current && !previous.module && GetLastError()==ERROR_MOD_NOT_FOUND) return;
    if (previous.module==1 && current) return;
    if (g_ready.load()) {
        InterlockedExchange(&g_epochInvalidateRequested,1);
        InterlockedIncrement(&g_cancelGeneration);
    }
    if (!current) {g_menuOwner.Publish({1,nullptr}); return;}
    HMODULE owner=nullptr;
    if (!GetModuleHandleExW(0,L"DesertLinkModMenu.asi",&owner)) {
        g_menuOwner.Publish({1,nullptr});
        return;
    }
    g_menuOwner.Publish({1,nullptr});
    const superjump::boss::Reader reader{nullptr,ReadBossMemory};
    if (const auto menu=superjump::menu60::IdentifyRetainedMenu(reader,owner)) {
        g_menuOwner.Publish(menu);
        Log("DesertLink: verified movement provider; standalone triggers share ground gameplay; flight owns flight frames");
    } else {
        FreeLibrary(owner);
        Log("Unknown Menu owner, motion disabled");
    }
}

static bool MenuAllowsBoost(const superjump::boss::Reader& reader) {
    using namespace superjump::menu60;
    const auto menu=g_menuOwner.Load();
    if (!menu.module) return true;
    if (!menu) return false;
    if (!FlightAllowsBoost(reader,menu)) return false;
    // The DELTA producer writes the configured absolute delta only for a
    // standalone request. Ordinary embedded jump remains in Menu locomotion.
    uint32_t enabled=0, repeated=0;
    const auto slot=menu.module+menu.profile->jumpEnabled;
    return reader.Get(slot,enabled) && enabled<=1 &&
           reader.Get(slot,repeated) && enabled==repeated;
}

struct GuardDecision {
 superjump::boss::Result encounter{};
 superjump::context::UiResult ui{};
 superjump::traversal::Snapshot native{};
 ForegroundSnapshot foreground{};bool focused=false,cursor=false,blocked=true;
 const char* reason="unknown";
};
#ifdef SUPERJUMP_TESTING
// Only the offline harness supplies samples. Both builds use the same epoch,
// guard decisions, queue and frame consumer below.
static const GuardDecision* g_fixtureSample=nullptr;
#endif
// Caller holds g_eligibilityLock. Both worker and frame consumer use this path.
static GuardDecision EvaluateBoostEligibility() {
 using namespace superjump;
 boss::Reader reader{nullptr,ReadBossMemory};
#ifdef SUPERJUMP_TESTING
 if(g_testGuardReader.read)reader=g_testGuardReader;
#endif
 GuardDecision d{};
 if(InterlockedExchange(&g_epochInvalidateRequested,0))g_traversalEpoch={};
 const LONG generation=InterlockedCompareExchange(&g_cancelGeneration,0,0);
#ifdef SUPERJUMP_TESTING
 if(g_fixtureSample) d=*g_fixtureSample;
 else {
#endif
 d.encounter=boss::Sample(reader,g_bossProfile);
 d.ui=context::SampleUi(reader,g_bossProfile);
 d.foreground=ReadForegroundWindow();
 d.focused=d.foreground.focused;
 d.cursor=CursorVisibleDiagnostic();
#ifdef SUPERJUMP_TESTING
 }
 if(g_testForeground>=0)d.focused=g_testForeground!=0;
#endif
 const auto menuOwner=g_menuOwner.Load();
#ifdef SUPERJUMP_TESTING
 const bool verifyMovement=g_nativeMovementChecksReady;
#else
 constexpr bool verifyMovement=true;
#endif
 const bool motionAllowed=!verifyMovement ||
    classic::BoostMovementReady(reader,g_bossProfile,menuOwner,FreedomFlyerModule());
 const bool menuAllowed=motionAllowed && MenuAllowsBoost(reader);
 const bool context_allowed=g_enabled && menuAllowed && !context::BlocksBoost(d.ui,d.encounter,d.focused,d.cursor);
 bool traversalValid=g_traversalProfileValid;
 if(g_nativeMovementChecksReady){
  traversalValid=traversalValid && classic::TraversalReady(reader,g_bossProfile,menuOwner,menu60::PrivateExecutable,
                                                  classic::AngelsAndDemonsModule());
 }
#ifdef SUPERJUMP_TESTING
 if(!g_fixtureSample)
#endif
 d.native=traversal::Sample(reader,g_bossProfile,traversalValid);
 const bool coherent=d.native.valid&&d.native.root==d.encounter.world_root&&d.native.context==d.encounter.context&&d.native.actor==d.encounter.player&&d.native.uid==d.encounter.player_uid;
 const uintptr_t currentBody=d.native.valid&&coherent?d.native.frame_body:0;
 if(g_currentFrameBody.exchange(currentBody)!=currentBody){memset((void*)&g_lastDelta,0,sizeof(g_lastDelta));g_deltaBody=0;g_deltaGeneration=0;}
 // A valid newly grounded actor still cancels every request from the old
 // actor/context. Fresh eligibility and request ownership are separate.
 if(d.native.valid&&g_traversalEpoch.actor&&!traversal::SameIdentity(g_traversalEpoch,d.native)){
  StopDelivery("actor-change");InterlockedIncrement(&g_cancelGeneration);g_traversalEpoch={};memset((void*)&g_lastDelta,0,sizeof(g_lastDelta));g_deltaBody=0;g_deltaGeneration=0;
 }
 d.blocked=!traversal::Allows(g_traversalEpoch,d.native,context_allowed&&coherent);
 if(InterlockedCompareExchange(&g_epochInvalidateRequested,0,0)||generation!=InterlockedCompareExchange(&g_cancelGeneration,0,0)){d.blocked=true;g_traversalEpoch={};}
 d.reason=!d.blocked?"ready":!g_enabled?"disabled":!d.focused?"focus":
    !motionAllowed?"movement":!menuAllowed?"flight-or-menu":
    d.ui.state!=context::UiState::Gameplay?"ui":boss::BlocksBoost(d.encounter)?"encounter":
    !traversalValid?"traversal-owner":!d.native.valid?"traversal":
    !coherent || d.ui.world_root!=d.encounter.world_root?"identity":
    d.native.lane0!=7 || d.native.lane1!=7?"axiom":
    generation!=InterlockedCompareExchange(&g_cancelGeneration,0,0)?"invalidated":"await-ground";
 InterlockedExchange(&g_contextBlocked,d.blocked?1:0);
 if(d.blocked){g_lastBlock.store(d.reason,std::memory_order_release);StopDelivery(d.reason);InterlockedIncrement(&g_cancelGeneration);}
 // Do not let a delayed or interrupted airborne request survive a landing.
 if(!d.blocked && g_queuedAirOnly && d.native.grounded) StopDelivery("landed");
 return d;
}
static void ConsumeBoostFrame(float* delta,uintptr_t nativeBody,uintptr_t nativeDestination) {
 const DWORD savedLastError=GetLastError();
 // The worker owns actor acquisition. Foreign physics bodies return
 // before touching the potentially changing client roster.
 if(!nativeBody||nativeBody!=g_currentFrameBody.load(std::memory_order_acquire)||
    nativeDestination!=nativeBody+0x90){SetLastError(savedLastError);return;}
 // The current sampler owns validation. A skipped observation cannot
 // change a player's epoch or supply a delta. Never wait on physics.
 if(!TryAcquireSRWLockExclusive(&g_eligibilityLock)){
  if(nativeBody!=g_currentFrameBody.load()||nativeDestination!=nativeBody+0x90){SetLastError(savedLastError);return;}
  // A busy sampler is not evidence of ineligibility. Do not touch the
  // destination, advance the request, extend its deadline or wait here.
  // The next available frame has to validate the entire contract again.
  if(g_enabled.load(std::memory_order_acquire) && GameHasForeground()) {
   if(FramesLeft()>0) g_deferredFrames.fetch_add(1,std::memory_order_relaxed);
   else g_observationOverlaps.fetch_add(1,std::memory_order_relaxed);
   SetLastError(savedLastError);return;
  }
  g_lastBlock.store("disabled-or-focus",std::memory_order_release);
  g_deliveryOverlaps.fetch_add(1,std::memory_order_relaxed);
  StopDelivery("disabled-or-focus");
  InterlockedExchange(&g_epochInvalidateRequested,1);
  InterlockedExchange(&g_contextBlocked,1);
  InterlockedIncrement(&g_cancelGeneration);SetLastError(savedLastError);return;
 }
 const auto decision=EvaluateBoostEligibility();
 if(!decision.native.valid||nativeBody!=decision.native.frame_body||nativeDestination!=nativeBody+0x90){ReleaseSRWLockExclusive(&g_eligibilityLock);SetLastError(savedLastError);return;}
 // A blocked sample belongs to the revoked context, even if the
 // cancellation counter was already advanced while evaluating it.
 if (decision.blocked) {
  g_deltaBody=0;g_deltaAt=0;
  ReleaseSRWLockExclusive(&g_eligibilityLock);SetLastError(savedLastError);return;
 }
 // Publish only the authoritative player's original (pre-boost) frame.
 memcpy((void*)&g_lastDelta,delta,sizeof(g_lastDelta));g_deltaBody=nativeBody;g_deltaAt=GetTickCount64();g_deltaGeneration=InterlockedCompareExchange(&g_cancelGeneration,0,0);
 if(FramesLeft()>0) {
  const bool expired=GetTickCount64()>g_nextDeadline;
  const bool owned=g_queuedGeneration==InterlockedCompareExchange(&g_cancelGeneration,0,0)
      && superjump::traversal::SameIdentity(g_queuedEpoch,decision.native);
  if(expired || !owned) {
   StopDelivery(expired?"frame-timeout":"request-owner");
   ReleaseSRWLockExclusive(&g_eligibilityLock);SetLastError(savedLastError);return;
  }
  superjump::boss::Reader reader{nullptr,ReadBossMemory};
#ifdef SUPERJUMP_TESTING
  if(g_testGuardReader.read)reader=g_testGuardReader;
#endif
#ifdef SUPERJUMP_TESTING
  const bool verifyWriter=g_nativeMovementChecksReady;
#else
  constexpr bool verifyWriter=true;
#endif
  if (!MotionOwned() || !MenuAllowsBoost(reader) || (verifyWriter &&
        !superjump::classic::BoostMovementReady(reader,g_bossProfile,g_menuOwner.Load(),FreedomFlyerModule()))) {
   StopDelivery("writer-changed");
   InterlockedIncrement(&g_cancelGeneration);
   g_traversalEpoch={};
   ReleaseSRWLockExclusive(&g_eligibilityLock);
   SetLastError(savedLastError);
   return;
  }
  const bool eligible=g_enabled.load(std::memory_order_acquire) && GameHasForeground() &&
      MotionOwned() &&
      g_queuedGeneration==InterlockedCompareExchange(&g_cancelGeneration,0,0) &&
      !InterlockedCompareExchange(&g_epochInvalidateRequested,0,0);
  const auto now=GetTickCount64();
  if(!eligible || now>g_nextDeadline) {
   StopDelivery(!eligible?"focus-or-ownership":"frame-timeout");
  } else {
   // A concurrent loss of focus can still revoke this claim. Never apply
   // accumulated offsets in a single callback or touch any other vector lane.
   const LONG left=FramesLeft();
   if(left>0 && InterlockedCompareExchange(&g_boostRemaining,left-1,left)==left) {
    const uint32_t bits=g_boostYBits.load();
    memcpy(delta+1,&bits,sizeof(bits));
    g_lastAppliedBits.store(bits);
    g_delivered.fetch_add(1,std::memory_order_release);
    g_nextDeadline=now+kFrameWaitMs;
   }
  }
 }
 ReleaseSRWLockExclusive(&g_eligibilityLock);
 SetLastError(savedLastError);
}
struct JumpSample {
    LONG generation=0;
    Vec4f delta{};
    bool deltaValid=false;
    ULONGLONG ageMs=0;
    bool valid=false, grounded=false;
    bool Airborne() const {return valid && !grounded;}
};
// The ground sample is the same repeated, owned traversal read that passed
// eligibility. Vertical speed can be zero at the apex or absent on a skipped
// observation. It cannot prove either contact or loss of contact.
static JumpSample SampleJumpLocked(const GuardDecision& d) {
    JumpSample s{};
    s.generation=InterlockedCompareExchange(&g_cancelGeneration,0,0);
    const auto body=g_currentFrameBody.load();
    s.valid=!d.blocked && d.native.valid && body && d.native.frame_body==body &&
        g_traversalEpoch.ready && superjump::traversal::SameIdentity(g_traversalEpoch,d.native) &&
        !InterlockedCompareExchange(&g_epochInvalidateRequested,0,0);
    s.grounded=d.native.grounded;
    if(g_deltaBody && g_deltaBody==body && g_deltaGeneration==s.generation) {
        s.ageMs=GetTickCount64()-g_deltaAt;
        s.deltaValid=s.ageMs<=100;
        if(s.deltaValid) memcpy(&s.delta,(const void*)&g_lastDelta,sizeof(s.delta));
    }
    return s;
}
static bool StationaryForKeypress(const JumpSample& sample);
static bool QueueBoost(LONG expectedGeneration,bool requireAir,const char* trigger="fixture") {
    AcquireSRWLockExclusive(&g_eligibilityLock);
    const auto decision=EvaluateBoostEligibility();
    const auto jump=SampleJumpLocked(decision);
    bool queued=MotionOwned() && std::isfinite(g_boostY) && g_boostY>0 && jump.valid &&
        StationaryForKeypress(jump) &&  (!requireAir || jump.Airborne()) &&
        expectedGeneration==jump.generation && g_boostFrames>0 && !g_report.requested && FramesLeft()==0;
    if(queued) {
        g_queuedEpoch=g_traversalEpoch;
        g_queuedGeneration=expectedGeneration;
        g_queuedAirOnly=requireAir;
        const auto now=GetTickCount64();
        g_nextDeadline=now+kFrameWaitMs;
        g_boostYBits.store(std::bit_cast<uint32_t>(g_boostY));
        g_stopReason.store("pending");
        const auto deferred=g_deferredFrames.load();
        InterlockedExchange(&g_boostRemaining,g_boostFrames);
        if(InterlockedCompareExchange(&g_epochInvalidateRequested,0,0) ||
           expectedGeneration!=InterlockedCompareExchange(&g_cancelGeneration,0,0)) {
            StopDelivery("queue-invalidated");
            queued=false;
        } else {
            g_report={g_report.id+1,static_cast<unsigned>(g_boostFrames),g_delivered.load(),deferred,now,trigger};
        }
    }
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    if (queued) LogFmt("FIRE queued id=%u trigger=%s frames=%u boost_y=%.3f producer=MotionBranch",
                       g_report.id,trigger,g_report.requested,g_boostY);
    return queued;
}

// Worker drains one report before accepting another request. The callback
// never logs and never waits on this lock.
static void ReportDelivery() {
    if(!g_report.requested) return;
    AcquireSRWLockExclusive(&g_eligibilityLock);
    const auto now=GetTickCount64();
    if(now>g_nextDeadline) StopDelivery("frame-timeout");
    if(FramesLeft()>0) {
        ReleaseSRWLockExclusive(&g_eligibilityLock);
        return;
    }
    const auto report=g_report;
    const unsigned applied=g_delivered.load(std::memory_order_acquire)-report.deliveredStart;
    const unsigned deferred=g_deferredFrames.load()-report.deferredStart;
    const bool complete=applied==report.requested;
    const auto reason=complete?"complete":g_stopReason.load();
    g_report.requested=0;
    g_queuedAirOnly=false;
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    LogFmt("delivery id=%u applied=%u/%u deferred=%u elapsed_ms=%llu reason=%s trigger=%s",
           report.id,applied,report.requested,deferred,now-report.start,reason,report.trigger);
}

static bool RefreshBoostContext(bool forceDiagnostic=false, const char** why=nullptr, JumpSample* sample=nullptr) {
    using namespace superjump;
    AcquireSRWLockExclusive(&g_eligibilityLock);
    const auto decision=EvaluateBoostEligibility();
    if(sample) *sample=SampleJumpLocked(decision);
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    if(why) *why=decision.reason;
    const auto& encounter=decision.encounter;const auto& ui=decision.ui;const auto& foreground=decision.foreground;
    const bool focused=decision.focused,cursor=decision.cursor,blocked=decision.blocked;
    static uint32_t nativeMessages=0;static uintptr_t lastNativeActor=0;static unsigned lastNativeCode=~0U;
    const auto& native=decision.native;
    const unsigned nativeCode=(unsigned(native.reason)<<24)|(unsigned(native.lane0)<<16)|(unsigned(native.lane1)<<8)|(native.grounded?2U:0U)|(blocked?1U:0U);
    if(nativeMessages<128&&(forceDiagnostic||lastNativeActor!=native.actor||lastNativeCode!=nativeCode)){
        LogFmt("native traversal: actor=0x%llX uid=%08X component=0x%llX body=0x%llX valid=%d reason=%u lanes=%u/%u grounded=%d blocked=%d cancellation=%ld",(uint64_t)native.actor,native.uid,(uint64_t)native.component,(uint64_t)native.frame_body,native.valid?1:0,unsigned(native.reason),unsigned(native.lane0),unsigned(native.lane1),native.grounded?1:0,blocked?1:0,g_cancelGeneration);
        lastNativeActor=native.actor;lastNativeCode=nativeCode;++nativeMessages;
    }
    static uintptr_t previous_player=0,previous_vtable=0;
    static unsigned previous_state=~0U,previous_reason=~0U,previous_ui=~0U,previous_ui_reason=~0U;
    static uint8_t previous_mode=0xFF,previous_submode=0xFF;
    static bool previous_focused=false,previous_blocked=true;
    static uint32_t messages=0;
    static DWORD lastContextDiagnostic=0;
    const DWORD contextNow=GetTickCount();
    const bool changed=previous_player!=encounter.player || previous_vtable!=encounter.actual_vtable ||
        previous_state!=static_cast<unsigned>(encounter.state) || previous_reason!=static_cast<unsigned>(encounter.reason) ||
        previous_ui!=static_cast<unsigned>(ui.state) || previous_ui_reason!=static_cast<unsigned>(ui.reason) ||
        previous_mode!=ui.mode || previous_submode!=ui.submode || previous_focused!=focused || previous_blocked!=blocked;
    if((g_inputDiagnostics && forceDiagnostic) || (messages<128 && (messages==0 || changed)) || (g_inputDiagnostics && contextNow-lastContextDiagnostic>=15000)) {
        LogFmt("input context: nativeUi=%s uiReason=%u mode=%u subtype=%u dirty=%u queued=%u modeRequests=%08X subtypeRequests=%08X worldState=%u gameplayEnabled=%u foreground=%d foregroundReason=%u foregroundHwnd=0x%llX foregroundOwner=%lu foregroundThread=%lu selfPid=%lu osCursor=%d boss=%s bossReason=%u player=0x%llX vtable=0x%llX context=0x%llX uid=%08X bossUid=%08X blocked=%d motionBlocked=%ld",
            ui.state==context::UiState::Gameplay?"gameplay":ui.state==context::UiState::Prohibited?"prohibited":"unknown",
            static_cast<unsigned>(ui.reason),ui.mode,ui.submode,ui.dirty,ui.queued,ui.mode_requests,ui.subtype_requests,ui.world_state,ui.gameplay_enabled,focused?1:0,foreground.reason,static_cast<unsigned long long>(foreground.window),
            foreground.owner,foreground.thread,GetCurrentProcessId(),cursor?1:0,
            encounter.state==boss::State::Active?"active":encounter.state==boss::State::Inactive?"inactive":"unknown",
            static_cast<unsigned>(encounter.reason),static_cast<unsigned long long>(encounter.player),
            static_cast<unsigned long long>(encounter.actual_vtable),static_cast<unsigned long long>(encounter.context),
            encounter.player_uid,encounter.boss_uid,blocked?1:0,g_contextBlocked);
        if(g_inputDiagnostics) LogFmt("boss detail: uid=%08X stage=%u combat=0x%llX engaged=%d selector=%u direct=%u action=%u local=%u engagementCounts=%u/%u/%u listCounts=%u/%u/%u opponents=%u missing=%u infoSeen=%u firstUid=%08X firstInfo=%u firstBossFlag=%u",
            encounter.player_uid,encounter.trace_stage,static_cast<unsigned long long>(encounter.combat),encounter.legacy_engaged?1:0,
            encounter.selector,encounter.direct_flag,encounter.action_flag,encounter.local_count,
            encounter.engagement_counts[0],encounter.engagement_counts[1],encounter.engagement_counts[2],
            encounter.list_counts[0],encounter.list_counts[1],encounter.list_counts[2],encounter.opponents,encounter.missing_uids,
            encounter.info_seen,encounter.first_candidate_uid,encounter.first_info_index,encounter.first_boss_flag);
        ++messages;lastContextDiagnostic=contextNow;
    }
    previous_player=encounter.player;previous_vtable=encounter.actual_vtable;
    previous_state=static_cast<unsigned>(encounter.state);previous_reason=static_cast<unsigned>(encounter.reason);
    previous_ui=static_cast<unsigned>(ui.state);previous_ui_reason=static_cast<unsigned>(ui.reason);
    previous_mode=ui.mode;previous_submode=ui.submode;previous_focused=focused;previous_blocked=blocked;
    return blocked;
}

// Manual controls are independent of either double-jump detector. The input
// worker calls this only after confirming that the game owns the foreground.
struct KeypressInput {
    bool key=false, mods=false, held=false;
    uint16_t buttons=0, mask=0;
    uint8_t slots=0, provider=0;
};
static KeypressInput ReadKeypressInput() {
    KeypressInput in;
    in.key=cdinput::KbDown(g_hotkeyKey);
    in.mods=in.key && (!g_hotkeyMod || cdinput::KbDown(g_hotkeyMod)) &&
            (!g_hotkeyMod2 || cdinput::KbDown(g_hotkeyMod2));
    in.mask=static_cast<uint16_t>(g_xiBtn|g_xiMod);
    if(g_xiBtn) {
        in.buttons=cdinput::XInputButtons(&in.slots,&in.provider);
        in.held=(in.buttons & in.mask)==in.mask;
    }
    return in;
}

enum class KeypressAction { None, Keyboard, Controller, Locked, Context };
struct KeypressState {
    bool neutralRequired=true, keyDown=false, held=false, consumed=false;
    DWORD since=0, idleSince=0, lockoutStart=0;
    bool lockout=false;
    uint16_t previousButtons=0;
    uint8_t slots=0, provider=0;

    void Block(DWORD now) {
        lockoutStart=now;
        lockout=true;
    }
    KeypressAction Step(DWORD now,const KeypressInput& in,bool blocked,bool changed) {
        using namespace superjump;
        const auto delay=[](int ms){return static_cast<DWORD>((std::max)(ms,0));};
        const bool switched=slots!=in.slots || provider!=in.provider;
        slots=in.slots;
        provider=in.provider;
        const bool other=(in.buttons & 0xE2FFu & ~in.mask & ~previousButtons)!=0;
        previousButtons=in.buttons;
        if (blocked || changed || switched) {
            neutralRequired=true;
            if (blocked) Block(now);
        }
        if(neutralRequired) {
            keyDown=in.key;
            held=false;
            consumed=false;
            idleSince=now;
            if(!blocked && !in.key && !(in.buttons & in.mask)) neutralRequired=false;
            return blocked && (in.key || in.held) ? KeypressAction::Context : KeypressAction::None;
        }
        if(lockout && now-lockoutStart>=delay(g_controllerLockoutMs)) lockout=false;
        const auto kb=EvaluateKeyboardKeypress(g_triggerMode,in.key,keyDown,in.mods,false,lockout);
        keyDown=in.key;
        KeypressAction action=KeypressAction::None;
        if(kb==KeyboardKeypressDecision::Trigger) action=KeypressAction::Keyboard;
        if(kb==KeyboardKeypressDecision::SuppressedSession) action=KeypressAction::Locked;
        if(in.held && !held) {
            since=now;
            consumed=false;
        }
        if(other && (in.held || lockout)) {
            Block(now);
            if(in.held) consumed=true;
        }
        if(in.held) {
            if(!consumed && now-since>=delay(g_controllerHoldMs)) {
                consumed=true;
                if(action==KeypressAction::None)
                    action=(lockout || now-idleSince<delay(g_controllerIdleMs))
                        ? KeypressAction::Locked : KeypressAction::Controller;
            }
        } else {
            if(held && !consumed) Block(now);
            consumed=false;
            if(!in.buttons) idleSince=now;
        }
        held=in.held;
        return action;
    }
};

static bool StationaryForKeypress(const JumpSample& sample) {
    if(!sample.valid) return false;
    if(!g_requireStationary) return true;
    if(!sample.deltaValid) return false;
    const auto x=sample.delta.x,z=sample.delta.z;
    const float horizontal=std::sqrt(x*x+z*z);
    return std::isfinite(horizontal) && std::isfinite(g_stationaryThresh) && horizontal<=g_stationaryThresh;
}

static void CancelKeypressInput(KeypressState& state) {
    state={};
    InterlockedExchange(&g_epochInvalidateRequested,1);
    InterlockedIncrement(&g_cancelGeneration);
    InterlockedExchange(&g_contextBlocked,1);
    StopDelivery("focus-or-disabled");
}

static void ModThread() {
    g_workerStart=GetTickCount64();
    char path[MAX_PATH]={};
    const auto pathSize = GetModuleFileNameA(g_ownModule, path, MAX_PATH);
    if (!pathSize || pathSize >= MAX_PATH) return;
    std::string dir(path);
    dir = dir.substr(0, dir.find_last_of("\\/")+1);
    SetKeypressIniDirectory(dir);
    g_log.open(dir + "SuperJump_Keypress.log");
    Log("Super Jump Keypress 1.5.99.4 loaded");
    LogFmt("settings path=%s standaloneKeypressINI=1 sharedINIRead=0", g_iniPath.c_str());
    LogFmt("standalone worker pid=%lu",GetCurrentProcessId());
    StartupStage("ini");
    LoadConfig();
    const int waitMs=IniInt("ChainYieldMs",45000);
    const int probeMs=IniInt("ChainProbeMs",100);
    StartupStage("host-and-lease");
    const superjump::boss::Reader reader{nullptr,ReadBossMemory};
    const auto base=reinterpret_cast<uintptr_t>(GetGameBase());
    if (!AcquireVariantLease() || GetModuleHandleW(L"SJNativeMotionTrace.asi")) {
        Log("Disabled: another Super Jump variant or trace owns the process");
        return;
    }
    StartupStage("discovery");
    const auto locate=[&] {
        return reinterpret_cast<uint8_t*>(superjump::motion::LocateProducer(reader,base,
            [base](uintptr_t address,size_t bytes) {
                return superjump::host::IsGameCode(reinterpret_cast<HMODULE>(base),address,bytes);
            }));
    };
    if (!base || !superjump::startup::ResolveBeforeDelay(g_initDelayMs,
        []{return GetTickCount64();},[](unsigned ms){Sleep(ms);},
        [&]{g_hookSite=locate();return g_hookSite!=nullptr;},
        [](std::uint64_t configured,std::uint64_t discovery,unsigned remaining) {
            LogFmt("startup stage=delay configured_ms=%llu discovery_ms=%llu remaining_ms=%u worker_ms=%llu",
                configured,discovery,remaining,GetTickCount64()-g_workerStart);
        })) {
        Log("ERROR: the native motion producer is missing or ambiguous"); return;
    }
    StartupStage("profile");
    g_bossProfile=superjump::boss::ValidateProfile(reader,base);
    if (!g_bossProfile.valid || (!g_bossProfile.current_layout && FreedomFlyerModule()) ||
        GetModuleHandleW(L"SJNativeMotionTrace.asi")) {
        Log("ERROR: native profile, trace or Freedom Flyer compatibility check refused motion setup"); return;
    }
    g_nativeMovementChecksReady=true;
    // DesertLink can publish the movement pair well after the ASI worker starts.
    namespace chain=superjump::classic;
    const auto probe=[&] {
        PollMenuOwner();
        return chain::MovementStage(reader,g_bossProfile,g_menuOwner.Load(),
                                    chain::AngelsAndDemonsModule(),FreedomFlyerModule());
    };
    const auto report=[&](chain::StartupStage stage,std::uint64_t elapsed,std::uint64_t budget,
                          std::uint64_t period,bool done) {
        const auto owner=g_menuOwner.Load();
        const auto v=chain::ObserveStartup(reader,base,owner);
        LogFmt("movement startup result=%s stage=%s elapsed_ms=%llu wait_ms=%llu poll_ms=%llu "
               "menu=%d angels=%d ready_flags=%u/%u targets_match=%d stock=%d/%d",
               stage==chain::StartupStage::Ready?"verified":done?"refused":"waiting",
               chain::StageName(stage),elapsed,budget,period,owner?1:0,
               chain::AngelsAndDemonsModule()?1:0,v.locomotion,v.stepper,v.targets,
               v.stockLocomotion,v.stockStepper);
    };
    StartupStage("movement");
    if (!chain::AwaitMovement(waitMs,probeMs,
                              []{return GetTickCount64();},[](unsigned ms){Sleep(ms);},probe,report)) {
        constexpr auto reason="Movement provider validation failed at startup. Motion producer untouched";
        Log(reason);
        return;
    }
    g_traversalProfileValid=true;
    if (g_bossProfile.current_layout && superjump::angels::Verify(
            reader,base+superjump::current_game::kLocomotion,base+superjump::current_game::kStepper,
            g_menuOwner.Load(),superjump::classic::AngelsAndDemonsModule(),false))
        Log("Shared DLMM and Angels and Demons movement verified");
    StartupStage("hook");
    const auto expected=ObserveOwners();
    const auto again=superjump::boss::ValidateProfile(reader,base);
    if (!again.valid || again.current_layout!=g_bossProfile.current_layout ||
        locate()!=g_hookSite || probe()!=chain::StartupStage::Ready ||
        expected!=ObserveOwners() || !InstallHook()) {
        Log("ERROR: native motion owner or producer contract changed, inactive"); return;
    }
    g_ready.store(true,std::memory_order_release);
    StartupStage("ready");
    Log("standalone motion active, verified eligibility required per frame");
    auto providers=expected;
    ULONGLONG audit=GetTickCount64()+1000;
    unsigned delivered=0;
    KeypressState controls{};
    DWORD lastIni=GetTickCount(),lastSuppressed=0;
    LONG seenCancellation=InterlockedCompareExchange(&g_cancelGeneration,0,0);
    LogFmt("keypress ready mode=ChordHold controller_hold_ms=%d stationary=%d threshold=%.4f boost_y=%.3f frames=%d",
           g_controllerHoldMs,int(g_requireStationary),g_stationaryThresh,g_boostY,g_boostFrames);
    while (true) {
        if (GetTickCount64()>=audit) {
            if (!MotionOwned() || GetModuleHandleW(L"SJNativeMotionTrace.asi") ||
                (g_bossProfile.current_layout && !superjump::current_game::VerifyBoss(reader,base))) {
                g_ready.store(false,std::memory_order_release);
                StopDelivery("ownership-change");
                ReportDelivery();
                Log("standalone disabled after ownership change");
                return;
            }
            auto count=g_delivered.load(std::memory_order_acquire);
            if (delivered!=count) {delivered=count;LogFmt("standalone boost frames applied=%u last_boost_y=%.3f",count,std::bit_cast<float>(g_lastAppliedBits.load()));}
            audit=GetTickCount64()+1000;
        }
        Sleep(16);
        ReportDelivery();
        PollMenuOwner();
        const auto observed=ObserveOwners();
        if (observed!=providers) {
            providers=observed;
            InterlockedExchange(&g_epochInvalidateRequested,1);
            InterlockedIncrement(&g_cancelGeneration);
            StopDelivery("movement-provider-change");
        }
        DWORD now = GetTickCount();
        if (now - lastIni > 1000) { lastIni = now; LoadConfig(); }
        if (!g_enabled || !GameHasForeground()) {
            CancelKeypressInput(controls);
            continue;
        }
        const auto in=ReadKeypressInput();
        if (!GameHasForeground()) {
            CancelKeypressInput(controls);
            continue;
        }
        JumpSample sample{};
        const char* reason="unverified";
        const bool blocked=RefreshBoostContext(false,&reason,&sample) || !sample.valid;
        const bool changed=sample.generation!=seenCancellation;
        seenCancellation=sample.generation;
        if (!GameHasForeground()) {
            CancelKeypressInput(controls);
            continue;
        }
        const auto action=controls.Step(now,in,blocked,changed);
        if(action==KeypressAction::Context || action==KeypressAction::Locked) {
            if (g_inputDiagnostics && now-lastSuppressed>=1000) {
                lastSuppressed=now;
                LogFmt("keypress suppressed device=%s reason=%s",in.key?(in.held?"both":"keyboard"):"controller",action==KeypressAction::Context ?
                    reason : "controller-session-or-idle");
            }
            continue;
        }
        if(action==KeypressAction::None) continue;
        const char* trigger=action==KeypressAction::Keyboard?"keyboard-chord":"controller-chord";
        if(!StationaryForKeypress(sample)) {
            LogFmt("keypress suppressed trigger=%s reason=%s dx=%.4f dz=%.4f threshold=%.4f age_ms=%llu",
                   trigger,sample.deltaValid?"moving":"no-fresh-player-motion",
                   sample.delta.x,sample.delta.z,g_stationaryThresh,sample.ageMs);
            continue;
        }
        if(g_animCrouch) {
            std::thread(SimulateCrouch,static_cast<UINT>(g_crouchKey),
                        static_cast<DWORD>((std::max)(g_crouchDurationMs,0))).detach();
            Sleep(80);
        }
        ReportDelivery();
        if(observed!=ObserveOwners() || !QueueBoost(sample.generation,false,trigger)) {
            if(g_inputDiagnostics) LogFmt("keypress queue refused trigger=%s reason=eligibility-or-active-request",trigger);
            continue;
        }

    }
}

static DWORD WINAPI StartWorker(void* module) {
    g_ownModule=static_cast<HMODULE>(module);
    if (!IsCrimsonDesertProcess() || !EnsureOwnPinned()) return 0;
    g_startedInGame=true;
    try { ModThread(); }
    catch (...) {
        g_ready.store(false,std::memory_order_release);
        StopDelivery("worker-exception"); ReportDelivery();
        Log("standalone worker disabled after exception");
    }
    return 0;
}

static bool in_game_process() noexcept {
    return superjump::host::GameExecutable()!=nullptr;
}
BOOL APIENTRY DllMain(HMODULE module,DWORD reason,LPVOID) {
    if (reason==DLL_PROCESS_ATTACH && in_game_process()) {
        HANDLE worker=CreateThread(nullptr,0,StartWorker,module,0,nullptr);
        if (worker) CloseHandle(worker);
    }
    return TRUE;
}
