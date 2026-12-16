#include "BoostConfig.h"
#include "Delivery.h"
#include "GameImage.h"
#include "HookGroup.h"
#include "JumpFrameQueue.h"
#include "LayoutValidation.h"
#include "NativeDoubleJump.h"
#include "PalmPublishPolicy.h"
#include "SessionLog.h"

#include "PalmActionBinding.h"
#include <SuperJumpHostPolicy.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <immintrin.h>
#include <mutex>
#include <new>
#include <string>

namespace superjump {
namespace {

constexpr unsigned boostFrames = 5;
constexpr std::uint64_t startDeadlineMs = 250;
constexpr boss::Reader reader{nullptr, ReadGameMemory};

struct NativeContext {
    const DWORD error = GetLastError();
    const unsigned mxcsr = _mm_getcsr();
    ~NativeContext() { _mm_setcsr(mxcsr); SetLastError(error); }
};

struct Handle {
    HANDLE value{};
    ~Handle() { if (value) CloseHandle(value); }
};

std::filesystem::path ModulePath(HMODULE module) {
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (!size || size >= path.size()) return {};
    path.resize(size);
    return path;
}

bool GameHasFocus() noexcept {
    const auto window = GetForegroundWindow();
    DWORD owner{};
    return window && GetWindowThreadProcessId(window, &owner) && owner == GetCurrentProcessId() &&
           GetForegroundWindow() == window;
}

bool SamePalmOwner(const motiontrace::Snapshot& a, const traversal::Snapshot& b) noexcept {
    return a.valid && b.valid && a.ground_known && a.root == b.root && a.context == b.context &&
        a.actor == b.actor && a.uid == b.uid && a.parts == b.parts && a.controller == b.controller &&
        a.movement_state == b.movement && a.physics == b.physics && a.contact == b.contact &&
        a.ground == b.ground && a.grounded == b.grounded && b.lane0 == 7 && b.lane1 == 7;
}

palm::Action CurrentAction(const motiontrace::Snapshot& snapshot, bool currentLayout) noexcept {
    const auto action = palm::binding::Classify(reader, snapshot, currentLayout);
    if (action.valid) return action.action;
    using A = palm::Action;
    const auto& slot = snapshot.upper.present && snapshot.upper.effective ? snapshot.upper : snapshot.lower;
    if (slot.present && slot.effective && !slot.suppressed) {
        switch (slot.skill_key) {
        case 15033: case 15155: case 15158: return A::GroundPalm;
        case 15035: case 10372: return A::OtherAir;
        case 10018: return A::Fall;
        case 10052: case 10053: return A::Freeclimb;
        case 15028: case 15031: case 15036: return A::Flight;
        case 15032: case 15037: return A::Swimming;
        default: break;
        }
    }
    return snapshot.grounded ? A::Ground : A::Unknown;
}

struct Decision {
    traversal::Snapshot actor;
    std::uint32_t hero{};
    bool allowed{};
};

struct Pending {
    traversal::Epoch owner;
    std::uintptr_t metadata{};
    std::uint64_t triggerTick{};
    std::uint32_t hero{};
    unsigned remaining{};
    float boostY{};
};

enum class Eligibility { Waiting, Unfocused, MovementBlocked, MenuOrEncounter, ActorUnknown,
                         TraversalBlocked, Gameplay };

struct JumpStats {
    unsigned frames{}, neutral{}, first{}, second{}, early{}, cooldown{}, missed{}, queued{}, cancelled{};
    unsigned nativeGround{}, nativeAir{}, nativeDoubleJump{}, nativeQueued{}, verifiedDamianeLaunch{};
    float maxRise{};
};

struct PalmStats {
    unsigned publications{}, nativeRejected{}, blocked{}, sampleRejected{}, profileRejected{}, recordRejected{};
    unsigned opening{}, palm1{}, palm2{}, palm3{}, queued{}, cancelled{};
};

constexpr std::size_t palmDetailLimit = 32;
struct PalmSlotDetail {
    bool present{}, effective{}, suppressed{}, openingSelector{};
    bool operator==(const PalmSlotDetail&) const = default;
};
struct PalmDetail {
    palm::binding::Reason reason{};
    palm::binding::ProbeDetail probe{};
    palm::Phase before{}, after{};
    PalmSlotDetail upper{}, lower{};
    bool grounded{}, upwardLaunch{}, ready{}, queued{};
    bool operator==(const PalmDetail&) const = default;
};

struct JumpReport {
    JumpStats counts{};
    PalmStats palms{};
    Eligibility eligibility{Eligibility::Waiting};
    std::uint32_t hero{};
    bool available{};
    std::array<PalmDetail, palmDetailLimit> details{};
    std::size_t detailCount{};
};

class Runtime;
std::atomic<Runtime*> activeRuntime{};

class Runtime {
public:
    explicit Runtime(HMODULE game) : game_(game),
        base_(reinterpret_cast<std::uintptr_t>(game)) {}

    bool Start(const std::filesystem::path& modulePath, const std::filesystem::path& gamePath) {
        log_.Start(modulePath, gamePath);
        config_.SetPath(modulePath.parent_path() / L"SuperJump_ThirdPalm.ini");
        PollBoostConfig(GetTickCount64());
        if (!AcquireLeases()) return Fail("startup", "VARIANT_REFUSED", "LeaseUnavailable");
        if (GetModuleHandleW(L"SJNativeMotionTrace.asi"))
            return Fail("startup", "VARIANT_REFUSED", "ConflictingProvider");

        const auto resolution = ResolveGameImage(game_);
        if (resolution.firstImageFailure.fault != ImageReadFault::None) {
            char fields[256]{};
            std::snprintf(fields, sizeof(fields),
                "resource=Group_A attempts=%u first_stage=%s first_reason=%s last_stage=%s last_reason=%s result=%s",
                resolution.attempts, resolution.firstImageFailure.stage,
                ImageReadReason(resolution.firstImageFailure.fault),
                resolution.imageFailure.stage, ImageReadReason(resolution.imageFailure.fault),
                resolution.imageFailure.fault == ImageReadFault::None ? "ACQUIRED" : "UNAVAILABLE");
            log_.Emit(LogLevel::Info, "scan", "IMAGE_SNAPSHOT_STATUS", fields);
        }
        if (resolution.error != ResolveError::None)
            return Fail("scan", "RESOLUTION_FAILED", ResolveReason(resolution.error));
        sites_ = resolution.live;
        log_.Emit(LogLevel::Info, "scan", "RESOLUTION_COMPLETED", sites_.sites.HasJumpCommit() ?
                  "result=AVAILABLE targets=2 jump_commit=VERIFIED" :
                  "result=AVAILABLE targets=2 jump_commit=UNVERIFIED");

        profile_ = boss::ValidateProfile(reader, base_);
        if (!profile_.valid || (profile_.current_layout && sites_.sites.motion != current_game::kMotion))
            return Fail("scan", "VALIDATION_FAILED", "ProfileMismatch");
        provider_ = palm::menu_mode::RetainExactMenu(reader);
        if (!AwaitLayout())
            return Fail("scan", "VALIDATION_FAILED", "NativeContractMismatch");

        const auto allocator = host::HookAllocator(game_);
        if (!allocator) return Fail("hook", "HOOK_INSTALL_FAILED", "AllocatorUnavailable");
        if (profile_.current_layout &&
            (!current_game::VerifyBoss(reader, base_) ||
             ValidateGameLayout(reader, profile_, provider_, sites_.sites.palm,
                                FreedomFlyerModule(), SuperGlideModule(),
                                AngelsAndDemonsModule()) != LayoutResult::Valid))
            return Fail("hook", "HOOK_INSTALL_FAILED", "NativeContractChanged");
        if (GetModuleHandleW(L"SJNativeMotionTrace.asi"))
            return Fail("hook", "HOOK_INSTALL_FAILED", "ConflictingTrace");
        const auto outcome = hooks_.Install(sites_, base_, allocator, {MotionCallback, PublisherCallback});
        if (outcome != HookOutcome::Installed) {
            const auto* reason = outcome == HookOutcome::Changed ? "OwnershipChanged" :
                outcome == HookOutcome::EnableFailed ? "EnableFailed" :
                outcome == HookOutcome::RetainedInert ? "RollbackIncomplete" : "PreparationFailed";
            return Fail("hook", "HOOK_INSTALL_FAILED", reason);
        }
        log_.Emit(LogLevel::Info, "hook", "HOOK_INSTALL_COMPLETED", "resource=Group_A targets=2 result=ACTIVE");
        nextAudit_ = GetTickCount64() + 1000;
        ready_.store(true, std::memory_order_release);
        activeRuntime.store(this, std::memory_order_release);
        log_.Emit(LogLevel::Info, "startup", "INITIALIZATION_COMPLETED", "mode=AUTOMATIC result=ACTIVE");
        return true;
    }

    void Run() noexcept {
        while (ready_.load(std::memory_order_acquire)) {
            Sleep(16);
            const auto now = GetTickCount64();
            if (now >= nextAudit_) {
                const char* failure = nullptr;
                if (!hooks_.StillOwned() || GetModuleHandleW(L"SJNativeMotionTrace.asi")) failure = "OwnershipChanged";
                else if (!sites_.DependenciesMatch()) failure = "NativeDependencyChanged";
                else if (profile_.current_layout && !VerifyCurrentPalm(reader, base_, provider_))
                    failure = "PalmContractChanged";
                if (failure) {
                    ready_.store(false, std::memory_order_release);
                    Fail("hook", "HOOK_VALIDATION_FAILED", failure);
                    break;
                }
                nextAudit_ = now + 1000;
            }
            PollBoostConfig(now);
            JumpReport report;
            std::array<Delivery::Event,16> events{};
            std::size_t count=0;
            {
                std::unique_lock lock(mutex_, std::try_to_lock);
                if (lock) {
                    const auto current = Evaluate();
                    if (current.allowed && current.hero == 1) UpdatePalmContext(current, now);
                    if (current.allowed && palm::Route(current.hero) == palm::Mode::DoubleJump)
                        ProcessJumpFrames(current.hero);
                    if (delivery_.Expired(GetTickCount64())) ResetActivation(GetTickCount64(),"progress-timeout");
                    report = CollectJumpReport(GetTickCount64());
                    while (count<events.size() && delivery_.Pop(events[count])) ++count;
                }
            }
            for (std::size_t i=0;i<count;++i) ReportDelivery(events[i]);
            ReportJump(report);
            ReportMovementPath();
            ReportBoosts();
        }
        {
            std::lock_guard lock(mutex_);
            ClearPending("ownership-change");
        }
        Delivery::Event e{};
        while (delivery_.Pop(e)) ReportDelivery(e);
        ReportBoosts();
        log_.Emit(LogLevel::Info, "runtime", "FEATURE_DEACTIVATED", "resource=Group_A result=INERT");
        log_.Emit(LogLevel::Info, "shutdown", "SESSION_ENDED", "result=INERT");
        log_.Close();
    }

    void RecordFailure() noexcept {
        ready_.store(false, std::memory_order_release);
        Fail("startup", "INITIALIZATION_FAILED", "RuntimeException");
        log_.Close();
    }

    void EndRefusedStartup() noexcept {
        log_.Emit(LogLevel::Info, "shutdown", "SESSION_ENDED", "result=DISABLED");
        log_.Close();
    }

private:
    static void MotionCallback(safetyhook::Context& context) noexcept {
        auto* const runtime = activeRuntime.load(std::memory_order_acquire);
        if (runtime && runtime->ready_.load(std::memory_order_acquire)) runtime->OnMotion(context);
    }

    static void PublisherCallback(safetyhook::Context& context) noexcept {
        auto* const runtime = activeRuntime.load(std::memory_order_acquire);
        if (runtime && runtime->ready_.load(std::memory_order_acquire)) runtime->OnPublisher(context);
    }

    bool Fail(std::string_view component, std::string_view event, const char* reason) noexcept {
        char fields[240]{};
        std::snprintf(fields, sizeof(fields),
            "stage=%.*s resource=Group_A reason=%s code=none action=STOP_GROUP result=DISABLED",
            int(component.size()), component.data(), reason);
        log_.Emit(LogLevel::Error, component, event, fields);
        return false;
    }

    static const char* ImageReadReason(ImageReadFault fault) noexcept {
        switch (fault) {
        case ImageReadFault::InvalidLayout: return "InvalidLayout";
        case ImageReadFault::ForeignRegion: return "ForeignRegion";
        case ImageReadFault::QueryUnavailable: return "QueryUnavailable";
        case ImageReadFault::ProtectionUnavailable: return "ProtectionUnavailable";
        case ImageReadFault::ReadUnavailable: return "ReadUnavailable";
        case ImageReadFault::None: return "none";
        }
        return "Unknown";
    }

    static const char* ResolveReason(ResolveError error) noexcept {
        switch (error) {
        case ResolveError::InvalidImage: return "ImageUnavailable";
        case ResolveError::MotionAmbiguous: case ResolveError::PalmAmbiguous: return "Ambiguous";
        case ResolveError::MotionMissing: case ResolveError::PalmMissing: return "NoValidatedTarget";
        case ResolveError::None: break;
        }
        return "Unknown";
    }

    bool AcquireLeases() {
        constexpr std::array<const wchar_t*, 2> names{
            L"Local\\CrimsonDesert.SuperJump.NormalVariants.", L"Local\\CrimsonDesert.SuperJump.PalmCollector."};
        for (std::size_t i = 0; i < leases_.size(); ++i) {
            const auto name = names[i] + std::to_wstring(GetCurrentProcessId());
            const auto lease = CreateMutexW(nullptr, FALSE, name.c_str());
            if (!lease) return false;
            if (GetLastError() == ERROR_ALREADY_EXISTS) {
                CloseHandle(lease);
                return false;
            }
            leases_[i].value = lease;
        }
        return true;
    }

    static uintptr_t FreedomFlyerModule() {
        const auto asi = GetModuleHandleW(L"FreedomFlyer.asi");
        const auto dll = GetModuleHandleW(L"FreedomFlyer.dll");
        // Two independently loaded providers cannot share one proof.
        if (asi && dll && asi != dll) return 1;
        return reinterpret_cast<uintptr_t>(asi ? asi : dll);
    }

    static uintptr_t SuperGlideModule() {
        return reinterpret_cast<uintptr_t>(GetModuleHandleW(L"SuperGlide.asi"));
    }

    static uintptr_t AngelsAndDemonsModule() {
        return reinterpret_cast<uintptr_t>(GetModuleHandleW(L"AngelsAndDemonsMenu.asi"));
    }

    super_glide::View SuperGlideMovement() const {
        return {reader,profile_.base+StepperRva(profile_),SuperGlideModule()};
    }

    bool AwaitLayout() {
        const auto validate = [&] {
            return ValidateGameLayout(reader,profile_,provider_,sites_.sites.palm,
                                      FreedomFlyerModule(),SuperGlideModule(),AngelsAndDemonsModule());
        };
        auto layout = validate();
        if (layout != LayoutResult::MovementMismatch ||
            (!provider_ && !FreedomFlyerModule() && !SuperGlideModule()))
            return layout == LayoutResult::Valid;
        log_.Emit(LogLevel::Info, "scan", "VALIDATION_RETRY",
                  "stage=startup resource=Group_A reason=ProviderNotReady action=RETRY result=PENDING");
        const auto deadline = GetTickCount64() + 15000;
        do {
            Sleep(25);
            layout = validate();
        } while (layout == LayoutResult::MovementMismatch && GetTickCount64() < deadline);
        return layout == LayoutResult::Valid;
    }

    std::uint32_t Hero(const traversal::Snapshot& actor) const {
        const auto read = [&] {
            std::uint16_t index{};
            std::uint32_t key{};
            boss::InfoEntry info{};
            return reader.Get(actor.status + 0x30, index) && boss::ReadInfoEntry(reader, profile_, index, info) &&
                reader.Get(info.info + (profile_.current_layout ? current_game::kCharacterKey : 8), key) ? key : 0U;
        };
        const auto first = read();
        return palm::Route(first) != palm::Mode::None && first == read() ? first : 0;
    }

    // Only the runtime mutex protects game samples and activation state. The
    // callbacks use try_lock; game code is never called while it is held.
    Decision Evaluate() {
        const auto now = GetTickCount64();
        if (invalidate_.exchange(false, std::memory_order_acq_rel)) Reset(now);
        if (!GameHasFocus()) {
            eligibility_ = Eligibility::Unfocused;
            LoseContext(now);
            return {};
        }
        auto flight = SuperGlideMovement();
        const auto path = (!flight.module || flight.Prepare(true)) ?
            ResolveMovementPath(flight.Reader(),profile_,provider_.Movement(),true,FreedomFlyerModule(),
                                AngelsAndDemonsModule()) :
            MovementPath::Unavailable;
        movementPath_.store(path, std::memory_order_relaxed);
        if (path == MovementPath::Unavailable) {
            eligibility_ = Eligibility::MovementBlocked;
            LoseContext(now);
            return {};
        }
        const auto encounter = boss::Sample(reader, profile_);
        const auto ui = context::SampleUi(reader, profile_);
        if (context::BlocksBoost(ui, encounter, true, false)) {
            eligibility_ = Eligibility::MenuOrEncounter;
            LoseContext(now);
            return {};
        }
        const auto actor = traversal::Sample(reader, profile_, true);
        const bool coherent = actor.valid && actor.root == encounter.world_root &&
            actor.context == encounter.context && actor.actor == encounter.player && actor.uid == encounter.player_uid;
        const auto hero = coherent ? Hero(actor) : 0;
        if (!hero) {
            eligibility_ = Eligibility::ActorUnknown;
            LoseContext(now);
            return {};
        }
        if (!traversal::SameIdentity(epoch_, actor) || hero != hero_) Reset(now);
        const bool allowed = traversal::Allows(epoch_, actor, true);
        hero_ = hero;
        eligibility_ = allowed ? Eligibility::Gameplay : Eligibility::TraversalBlocked;
        if (!allowed) ResetActivation(now);
        const auto doubleTarget = allowed && palm::Route(hero) == palm::Mode::DoubleJump ? actor.frame_body : 0;
        if (jumpFrames_.Target() != doubleTarget) jumpFrames_.SetTarget(doubleTarget, now);
        jumpMovement_.store(doubleTarget ? actor.movement : 0, std::memory_order_release);
        body_.store(allowed ? actor.frame_body : 0, std::memory_order_release);
        return {actor, hero, allowed};
    }

    void ResetActivation(std::uint64_t now,const char* reason="context-change") {
        palm_.Reset(now);
        doubles_.ResetContext();
        jumpMovement_.store(0, std::memory_order_release);
        if (jumpFrames_.Target()) jumpFrames_.SetTarget(0, now);
        if (pending_.remaining) {
            if (pending_.hero == 1) ++palmStats_.cancelled;
            else if (pending_.hero) ++jumpStats_.cancelled;
        }
        ClearPending(reason);
    }

    void ClearPending(const char* reason="action-change") {
        delivery_.Cancel(GetTickCount64(),reason);
        pending_ = {};
        pendingHero_.store(0, std::memory_order_release);
    }

    bool QueueBoost(std::uint32_t hero, std::uintptr_t metadata, std::uint64_t now, const char* trigger) {
        const auto strength=config_.Value();
        if (pending_.remaining || !ready_.load(std::memory_order_acquire) ||
            invalidate_.load(std::memory_order_acquire) || !GameHasFocus() ||
            !delivery_.Begin(hero,trigger,now,boostFrames,strength)) return false;
        pending_ = {epoch_, metadata, now, hero, boostFrames, strength};
        pendingHero_.store(hero, std::memory_order_release);
        return true;
    }

    void Reset(std::uint64_t now) {
        ResetActivation(now);
        epoch_ = {};
        hero_ = 0;
        ++generation_;
    }

    void LoseContext(std::uint64_t now) {
        if (hero_ || epoch_.actor) Reset(now);
        body_.store(0, std::memory_order_release);
    }

    palm::Identity PalmIdentity(const motiontrace::Snapshot& snapshot, const traversal::Snapshot& actor) const {
        return {snapshot.root, snapshot.context, snapshot.actor, snapshot.controller, snapshot.movement_state,
            actor.component, actor.frame_body, snapshot.uid, snapshot.hero_key, generation_};
    }

    void UpdatePalmContext(const Decision& current, std::uint64_t now) {
        const auto sample = motiontrace::ReadOnce(reader, profile_, 0);
        const auto next = motiontrace::ReadOnce(reader, profile_, 0);
        if (!SamePalmOwner(next, current.actor) || !sample.valid ||
            (motiontrace::ChangedFields(sample, next) & ~64U) || next.hero_key != 1) {
            palm_.Reset(now);
            if (pending_.hero == 1 && pending_.remaining) ++palmStats_.cancelled;
            ClearPending();
            return;
        }
        palm_.ObserveContext({PalmIdentity(next, current.actor), now, true, true, next.grounded,
                             CurrentAction(next, profile_.current_layout)});
        if (palm_.CurrentPhase() == palm::Phase::Idle) {
            if (pending_.hero == 1 && pending_.remaining) ++palmStats_.cancelled;
            ClearPending();
        }
    }

    void ObserveDoubleJumpCommit(const Decision& current, const motiontrace::Snapshot& sample,
                                 std::uint64_t now) {
        if (!SamePalmOwner(sample, current.actor) || sample.hero_key != current.hero) return;

        // The native state belongs to the current actor. The commit has to launch upwards.
        if (sample.grounded) ++jumpStats_.nativeGround;
        else ++jumpStats_.nativeAir;
        const auto isDoubleJump = [hero = current.hero](const motiontrace::Slot& slot) {
            return slot.present && slot.effective && !slot.suppressed &&
                   IsNativeDoubleJumpSkill(hero, slot.skill_key);
        };
        const auto velocity = std::bit_cast<float>(sample.jump_velocity_bits);
        if (pending_.remaining || !std::isfinite(velocity) || velocity <= 0.0f) return;
        if (!sample.grounded) {
            const bool skillMatches = isDoubleJump(sample.upper) || isDoubleJump(sample.lower);
            const bool consumerVerified = sites_.sites.HasJumpCommit() || profile_.current_layout;
            if (!QualifiesNativeAirLaunch(current.hero, skillMatches, consumerVerified)) return;
            ++jumpStats_.nativeDoubleJump;
            if (current.hero == 4 && !skillMatches) ++jumpStats_.verifiedDamianeLaunch;
        }

        const auto commit = sample.grounded ? NativeJumpCommit::GroundLaunch :
                                              NativeJumpCommit::AirborneDoubleJump;
        if (doubles_.ObserveCommit(now, commit) == JumpObservation::DoubleJump) {
            if (!QueueBoost(current.hero, 0, now,"native-double-jump")) return;
            ++jumpStats_.second;
            ++jumpStats_.queued;
            ++jumpStats_.nativeQueued;
        }
    }

    void RecordPalmDetail(const motiontrace::Snapshot& sample, const palm::binding::Result& action,
                          palm::Phase before, bool ready, bool queued) noexcept {
        if (palmDetailsSeen_ == palmDetailLimit) return;
        const auto describeSlot = [&](const motiontrace::Slot& slot, palm::native::Lane lane) {
            return PalmSlotDetail{slot.present, slot.effective, slot.suppressed,
                palm::binding::KnownOpeningSelector(slot, lane, profile_.current_layout)};
        };
        const auto upper = describeSlot(sample.upper, palm::native::Lane::Upper);
        const auto lower = describeSlot(sample.lower, palm::native::Lane::Lower);
        const bool upwardLaunch = std::bit_cast<float>(sample.jump_velocity_bits) > 0.0f;
        if (action.detail.candidate == palm::Action::Unknown && !upper.openingSelector &&
            !lower.openingSelector && !(sample.grounded && upwardLaunch)) return;
        const PalmDetail detail{action.reason, action.detail, before, palm_.CurrentPhase(),
            upper, lower, sample.grounded, upwardLaunch, ready, queued};
        const auto reported = palmDetails_.begin() + palmDetailsSeen_;
        if (std::find(palmDetails_.begin(), reported, detail) != reported) return;
        palmDetails_[palmDetailsSeen_++] = detail;
    }

    void OnPublisher(const safetyhook::Context& ctx) noexcept {
        const auto jumpMovement = jumpMovement_.load(std::memory_order_acquire);
        if (jumpMovement && ctx.rcx != jumpMovement) return;
        NativeContext preserve;
        std::uintptr_t caller{};
        if (!ReadGameMemory(nullptr, ctx.rsp, &caller, sizeof(caller))) return;
        const auto publication = ClassifyPalmPublication(sites_.sites, base_, caller, ctx.rcx,
                                                         static_cast<std::uint32_t>(ctx.r9));
        if (!publication) return;
        if (!publication->accepted) {
            nativeRejected_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock) {
            if (!jumpMovement) invalidate_.store(true, std::memory_order_release);
            return;
        }
        const auto current = Evaluate();
        if (!current.allowed) {
            ++palmStats_.blocked;
            return;
        }
        const auto now = GetTickCount64();
        const auto sample = motiontrace::Sample(reader, profile_, publication->nativeState);
        if (palm::Route(current.hero) == palm::Mode::DoubleJump) {
            ObserveDoubleJumpCommit(current, sample, now);
            return;
        }
        if (current.hero != 1) return;
        ++palmStats_.publications;
        if (!SamePalmOwner(sample, current.actor) || sample.hero_key != 1) {
            ++palmStats_.sampleRejected;
            ResetActivation(now);
            return;
        }
        const auto action = palm::binding::Classify(reader, sample, profile_.current_layout);
        const auto before = palm_.CurrentPhase();
        const bool ready = palm_.Ready();
        if (!action.valid) {
            ++palmStats_.profileRejected;
            if (action.reason == palm::binding::Reason::Record) ++palmStats_.recordRejected;
            ResetActivation(now);
            RecordPalmDetail(sample, action, before, ready, false);
            return;
        }
        switch (action.action) {
        case palm::Action::InitialJump: ++palmStats_.opening; break;
        case palm::Action::Palm1: ++palmStats_.palm1; break;
        case palm::Action::Palm2: ++palmStats_.palm2; break;
        case palm::Action::Palm3: ++palmStats_.palm3; break;
        default: break;
        }
        const auto identity = PalmIdentity(sample, current.actor);
        const bool queued = palm_.OnNative(
            {identity, now, ++sequence_, true, true, action.action, sample.grounded}, now) &&
            !sample.grounded && sample.upper.metadata &&
            QueueBoost(1, sample.upper.metadata, now,"third-palm");
        if (queued) {
            ++palmStats_.queued;
        }
        RecordPalmDetail(sample, action, before, ready, queued);
    }

    bool PalmWriteAllowed(const Decision& current) {
        const auto first = motiontrace::ReadOnce(reader, profile_, 0);
        const auto last = motiontrace::ReadOnce(reader, profile_, 0);
        if (!first.valid || !SamePalmOwner(last, current.actor) ||
            (motiontrace::ChangedFields(first, last) & ~64U) || last.grounded || last.hero_key != 1 ||
            last.upper.metadata != pending_.metadata) return false;
        const auto action = palm::binding::Classify(reader, last, profile_.current_layout);
        return action.valid && action.action == palm::Action::Palm3;
    }

    void OnMotion(safetyhook::Context& ctx) noexcept {
        const auto body = body_.load(std::memory_order_acquire);
        if (!body || ctx.rbx != body || ctx.r13 != body + 0x90) return;
        NativeContext preserve;
        const auto now = GetTickCount64();
        if (jumpFrames_.Target() == body) {
            if (!GameHasFocus()) {
                invalidate_.store(true, std::memory_order_release);
                return;
            }
            // Sample the game's original motion even if the worker is checking
            // layouts or reading actor state. Never feed the amplified frame back.
            if (!pendingHero_.load(std::memory_order_acquire)) {
                jumpFrames_.Capture(body, {now, ctx.xmm6.f32[1]});
                return;
            }
        }
        const auto ticket=delivery_.Ticket();
        std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock) {
            // Only a busy motion sample can be skipped. A missed Kliff
            // publication still invalidates the sequence in OnPublisher.
            if (!GameHasFocus() || !ready_.load(std::memory_order_acquire))
                invalidate_.store(true,std::memory_order_release);
            else if (body_.load(std::memory_order_acquire)==body &&
                     !invalidate_.load(std::memory_order_acquire))
                delivery_.Defer(ticket);
            return;
        }
        if (invalidate_.exchange(false, std::memory_order_acq_rel) || !GameHasFocus()) {
            LoseContext(now);
            return;
        }
        if (!pending_.remaining) return;
        if (!ticket || ticket!=delivery_.Ticket()) return;
        if (pending_.hero != 1 && now <= pending_.triggerTick) return;
        if (delivery_.Expired(now)) { ResetActivation(now,"progress-timeout"); return; }
        const auto accepted = Evaluate();
        if (!pending_.remaining || !accepted.allowed || accepted.actor.frame_body != body ||
            accepted.hero != pending_.hero || !traversal::SameIdentity(pending_.owner, accepted.actor) ||
            (pending_.hero == 1 && !PalmWriteAllowed(accepted)) || !hooks_.StillOwned() ||
            !sites_.DependenciesMatch() || invalidate_.load(std::memory_order_acquire)) {
            ResetActivation(now);
            return;
        }
        if (!ready_.load(std::memory_order_acquire) || !GameHasFocus()) {
            ResetActivation(now,"inactive-or-focus"); return;
        }
        if (!SuperGlideMovement().StillIdle() || !menu60::FlightAllowsBoost(reader,provider_.Movement())) {
            ResetActivation(now);
            return;
        }
        if (movementPath_.load(std::memory_order_relaxed) == MovementPath::SharedAngelsMovement) {
            auto flight = SuperGlideMovement();
            if ((flight.module && !flight.Prepare(true)) ||
                ResolveMovementPath(flight.Reader(), profile_, provider_.Movement(), true,
                                    FreedomFlyerModule(), AngelsAndDemonsModule()) !=
                    MovementPath::SharedAngelsMovement) {
                ResetActivation(now);
                return;
            }
        }
        const auto commitTime=GetTickCount64();
        const bool valid=ready_.load(std::memory_order_acquire) && GameHasFocus() &&
            !invalidate_.load(std::memory_order_acquire) && ticket==delivery_.Ticket();
        if (!delivery_.Commit(commitTime,valid,[&](float y){ctx.xmm6.f32[1]=y;})) {
            ResetActivation(commitTime,"write-invalidated"); return;
        }
        if (pending_.remaining == boostFrames) {
            appliedBoostY_.store(pending_.boostY, std::memory_order_relaxed);
            (pending_.hero == 1 ? palmBoosts_ : doubleBoosts_).fetch_add(1, std::memory_order_release);
        }
        if (!--pending_.remaining) ClearPending();
    }

    void ProcessJumpFrames(std::uint32_t hero) {
        const auto batch = jumpFrames_.Drain();
        const auto now = GetTickCount64();
        jumpStats_.frames += static_cast<unsigned>(batch.count);
        if (batch.missed) {
            jumpStats_.missed += batch.missed;
            doubles_.ResetMotion();
            return;
        }
        if (pending_.remaining) {
            if (delivery_.Expired(now)) ResetActivation(now,"progress-timeout");
            return;
        }
        for (const auto frame : batch.Samples()) {
            if (frame.tick > now || now - frame.tick > startDeadlineMs) {
                doubles_.ResetMotion();
                ++jumpStats_.missed;
                continue;
            }
            if (std::isfinite(frame.deltaY) && frame.deltaY > jumpStats_.maxRise)
                jumpStats_.maxRise = frame.deltaY;
            switch (doubles_.Observe(frame.tick, frame.deltaY, true)) {
            case JumpObservation::None: break;
            case JumpObservation::Neutral: ++jumpStats_.neutral; break;
            case JumpObservation::FirstImpulse: ++jumpStats_.first; break;
            case JumpObservation::TooSoon: ++jumpStats_.early; break;
            case JumpObservation::Cooldown: ++jumpStats_.cooldown; break;
            case JumpObservation::DoubleJump:
                ++jumpStats_.second;
                if (!QueueBoost(hero, 0, frame.tick,"original-motion")) return;
                ++jumpStats_.queued;
                return;
            }
        }
    }

    JumpReport CollectJumpReport(std::uint64_t now) {
        if (now < nextJumpReport_) return {};
        const auto stateChanged = eligibility_ != lastReportedEligibility_ || hero_ != lastReportedHero_;
        const auto& s = jumpStats_;
        palmStats_.nativeRejected += nativeRejected_.exchange(0, std::memory_order_relaxed);
        const bool palmActivity = palmStats_.publications || palmStats_.nativeRejected ||
                                  palmStats_.blocked || palmStats_.cancelled;
        const bool meaningful = s.first || s.second || s.early || s.cooldown || s.missed ||
                                s.queued || s.cancelled || s.nativeGround || s.nativeAir || palmActivity;
        if (!stateChanged && !meaningful && (!s.frames || framesReported_)) return {};
        if (stateChanged && !s.frames) framesReported_ = false;
        if (s.frames) framesReported_ = true;
        JumpReport report{s, palmStats_, eligibility_, hero_, true};
        const auto first = palmDetails_.begin() + palmDetailsReported_;
        report.detailCount = palmDetailsSeen_ - palmDetailsReported_;
        std::copy_n(first, report.detailCount, report.details.begin());
        palmDetailsReported_ = palmDetailsSeen_;
        lastReportedEligibility_ = eligibility_;
        lastReportedHero_ = hero_;
        nextJumpReport_ = now + 2500;
        jumpStats_ = {};
        palmStats_ = {};
        return report;
    }

    void ReportJump(const JumpReport& report) noexcept {
        if (!report.available) return;
        constexpr std::array state{"WAITING", "UNFOCUSED", "MOVEMENT_BLOCKED", "MENU_OR_ENCOUNTER",
            "ACTOR_UNKNOWN", "TRAVERSAL_BLOCKED", "GAMEPLAY"};
        const auto* hero = report.hero == 1 ? "Kliff" : report.hero == 4 ? "Damiane" :
                           report.hero == 6 ? "Oongka" : "Unknown";
        const auto& s = report.counts;
        char fields[384]{};
        std::snprintf(fields, sizeof(fields),
            "hero=%s context=%s frames=%u neutral=%u first=%u recognized=%u early=%u cooldown=%u missed=%u queued=%u cancelled=%u max_rise=%.4f native_ground=%u native_air=%u native_double_jump=%u native_queued=%u verified_damiane_launch=%u",
            hero, state[static_cast<std::size_t>(report.eligibility)], s.frames, s.neutral, s.first,
            s.second, s.early, s.cooldown, s.missed, s.queued, s.cancelled, s.maxRise,
            s.nativeGround, s.nativeAir, s.nativeDoubleJump, s.nativeQueued, s.verifiedDamianeLaunch);
        log_.Emit(LogLevel::Info, "runtime", "DOUBLE_JUMP_STATUS", fields);
        const auto& p = report.palms;
        if (p.publications || p.nativeRejected || p.blocked || p.cancelled) {
            std::snprintf(fields, sizeof(fields),
                "publications=%u native_rejected=%u blocked=%u sample_rejected=%u profile_rejected=%u record_rejected=%u opening=%u palm1=%u palm2=%u palm3=%u queued=%u cancelled=%u",
                p.publications, p.nativeRejected, p.blocked, p.sampleRejected, p.profileRejected, p.recordRejected,
                p.opening, p.palm1, p.palm2, p.palm3, p.queued, p.cancelled);
            log_.Emit(LogLevel::Info, "runtime", "PALM_STATUS", fields);
        }
        for (std::size_t i=0; i<report.detailCount; ++i) ReportPalmDetail(report.details[i]);
    }

    void ReportPalmDetail(const PalmDetail& detail) noexcept {
        constexpr std::array reasons{"SNAPSHOT", "NO_PROFILE", "SLOT", "METADATA", "PACKAGE",
            "RECORD", "CLIP", "CHANGED", "VALID"};
        constexpr std::array stages{"NONE", "INDEX", "DESCRIPTOR", "OWNER", "HEADER", "CONTENT"};
        constexpr std::array actions{"UNKNOWN", "GROUND", "OPENING", "PALM1", "PALM2", "PALM3",
            "GROUND_PALM", "OTHER_AIR", "FALL", "CLIMB", "FLIGHT", "SWIM"};
        constexpr std::array phases{"IDLE", "OPENING", "PALM1", "PALM2", "CONSUMED"};
        const auto index = [](auto value) { return static_cast<std::size_t>(value); };
        const auto& lower = detail.lower;
        const auto& upper = detail.upper;
        char fields[384]{};
        std::snprintf(fields, sizeof(fields),
            "result=%s record_stage=%s candidate=%s lane=%s tdj=%u grounded=%u upward=%u ready=%u phase=%s next=%s queued=%u "
            "upper_present=%u upper_effective=%u upper_opening=%u "
            "lower_present=%u lower_effective=%u lower_opening=%u lower_suppressed=%u",
            reasons[index(detail.reason)], stages[index(detail.probe.record)], actions[index(detail.probe.candidate)],
            detail.probe.candidate == palm::Action::Unknown ? "NONE" :
                detail.probe.lane == palm::native::Lane::Upper ? "UPPER" : "LOWER",
            unsigned(detail.probe.tdj_candidate), unsigned(detail.grounded), unsigned(detail.upwardLaunch),
            unsigned(detail.ready), phases[index(detail.before)], phases[index(detail.after)], unsigned(detail.queued),
            unsigned(upper.present), unsigned(upper.effective), unsigned(upper.openingSelector),
            unsigned(lower.present), unsigned(lower.effective), unsigned(lower.openingSelector), unsigned(lower.suppressed));
        log_.Emit(LogLevel::Info, "runtime", "PALM_ACTION_DETAIL", fields);
    }

    void PollBoostConfig(std::uint64_t now) noexcept {
        const auto status = config_.Poll(now);
        if (!status) return;
        const char* result = *status == BoostConfigStatus::Loaded ? "LOADED" :
            *status == BoostConfigStatus::Invalid ? "INVALID_RETAINED" : "UNAVAILABLE_RETAINED";
        char fields[96]{};
        std::snprintf(fields, sizeof(fields), "result=%s boost_y=%.3f", result, config_.Value());
        log_.Emit(LogLevel::Info, "config", "BOOST_CONFIG", fields);
    }

    void ReportDelivery(const Delivery::Event& event) noexcept {
        char fields[240]{};
        const auto hero=event.hero==1?"Kliff":event.hero==4?"Damiane":"Oongka";
        std::snprintf(fields,sizeof(fields),
            "id=%u hero=%s trigger=%s boost_y=%.3f applied=%u/%u deferred=%u elapsed_ms=%llu reason=%s",
            event.id,hero,event.trigger,event.strength,event.applied,event.requested,event.deferred,
            event.elapsed,event.reason);
        log_.Emit(LogLevel::Info,"runtime",event.queued?"BOOST_QUEUED":"BOOST_DELIVERY",fields);
    }

    void ReportBoosts() noexcept {
        const auto palms = palmBoosts_.exchange(0, std::memory_order_acquire);
        const auto doubles = doubleBoosts_.exchange(0, std::memory_order_acquire);
        if (!palms && !doubles) return;
        char fields[112]{};
        std::snprintf(fields, sizeof(fields), "palm=%u double_jump=%u result=APPLIED last_boost_y=%.3f",
                      palms, doubles, appliedBoostY_.load(std::memory_order_relaxed));
        log_.Emit(LogLevel::Info, "runtime", "BOOST_APPLIED", fields);
    }

    void ReportMovementPath() noexcept {
        const auto path = movementPath_.load(std::memory_order_relaxed);
        if (path == reportedMovementPath_) return;
        reportedMovementPath_ = path;
        if (path == MovementPath::NativeContinuation)
            log_.Emit(LogLevel::Info, "compat", "MOVEMENT_PATH", "mode=NATIVE_CONTINUATION result=AVAILABLE");
        if (path == MovementPath::SharedAngelsMovement)
            log_.Emit(LogLevel::Info, "compat", "MOVEMENT_PATH", "mode=SHARED_MOVEMENT result=AVAILABLE");
    }

    HMODULE game_{};
    const std::uintptr_t base_;
    std::array<Handle, 2> leases_;
    SessionLog log_;
    BoostConfig config_;
    LoadedSites sites_;
    HookGroup hooks_;
    boss::Profile profile_;
    palm::menu_mode::Provider provider_;
    std::atomic<bool> ready_{}, invalidate_{};
    std::atomic<std::uint32_t> pendingHero_{};
    std::mutex mutex_;
    traversal::Epoch epoch_;
    std::atomic<std::uintptr_t> body_{}, jumpMovement_{};
    std::uint32_t hero_{};
    std::int32_t generation_{};
    std::uint64_t sequence_{}, nextAudit_{};
    palm::Policy palm_;
    JumpFrameQueue jumpFrames_;
    NativeDoubleJump doubles_;
    Pending pending_;
    Delivery delivery_;
    JumpStats jumpStats_;
    PalmStats palmStats_;
    Eligibility eligibility_{}, lastReportedEligibility_{};
    std::uint32_t lastReportedHero_{};
    std::uint64_t nextJumpReport_{};
    bool framesReported_{};
    std::atomic<unsigned> palmBoosts_{}, doubleBoosts_{};
    std::atomic<unsigned> nativeRejected_{};
    std::array<PalmDetail, palmDetailLimit> palmDetails_{};
    std::size_t palmDetailsSeen_{}, palmDetailsReported_{};
    std::atomic<float> appliedBoostY_{};
    std::atomic<MovementPath> movementPath_{};
    MovementPath reportedMovementPath_{};
};

DWORD WINAPI StartRuntime(void* context) noexcept {
    const auto module = static_cast<HMODULE>(context);
    Runtime* runtime = nullptr;
    try {
        const auto gamePath = ModulePath(nullptr);
        if (!host::IsGameName(gamePath.c_str())) return 0;
        const auto modulePath = ModulePath(module);
        HMODULE self{};
        if (modulePath.empty() ||
            !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&StartRuntime), &self)) return 0;
        const auto game = GetModuleHandleW(nullptr);
        if (!game) return 0;
        // Owned callbacks and trampolines are process-lifetime. A lost patch
        // stays inert and its storage remains available until process exit.
        runtime = new (std::nothrow) Runtime(game);
        if (runtime && runtime->Start(modulePath, gamePath)) runtime->Run();
        else if (runtime) runtime->EndRefusedStartup();
    } catch (...) {
        if (runtime) runtime->RecordFailure();
    }
    return 0;
}

} // namespace
} // namespace superjump

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH && superjump::host::GameExecutable()) {
        const auto thread = CreateThread(nullptr, 0, superjump::StartRuntime, module, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
