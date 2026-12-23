#pragma once
#include "NativeContract.h"
#include "PublicSites.h"
namespace superjump::port {
struct Binding {
    static constexpr const char* owner="SuperJump_ThirdPalm";
    cdal::Feature movement{owner,"Movement and eligibility"};
    cdal::Feature trigger{owner,"Palm publication and native double jump"};
    std::string error;
    bool initialized{};
    void Off(const char* why) {
        if (!initialized) return;
        auto reason=cdal::build()+" "+why;
        movement.off(reason);
        trigger.off(reason);
    }
    bool Resolve(uintptr_t base,Contracts& data,cdal::Options opt={}) {
        opt.allow_scan=false;
        if (!cdal::init(opt)) {error=cdal::last_error();return false;}
        initialized=true;
        if (!cdal_build_matched()) {error="CDAL build mismatch";return false;}
        if (!movement.require({
            cdal::ids::WorldSystem::sInstance,
            cdal::ids::pa::ClientChildOnlyInGameActor::vftable,
            cdal::ids::PhysicsBody::IntegratePosition_Delta,
            cdal::ids::PhysicsBody::IntegratePosition_Write,
            cdal::ids::PhysicsBody::IntegratePosition,
            cdal::ids::pa::ClientUserActor::vftable,
            cdal::ids::pa::ClientActorManager::vftable,
            cdal::ids::ClientUserActor::ControlledActorOffset,
            cdal::ids::WorldSystem::ActorManager,
            cdal::ids::ClientActorManager::ControlledActor,
            cdal::ids::CharacterMovement::SolveMotion,
            cdal::ids::pa::ClientNormalInGameActor::vftable,
            cdal::ids::UiPhaseManager::ProcessTransitions,
            cdal::ids::PhysicsBody::IntegratePosition_CopyStep,
            cdal::ids::CharacterMovement::SolveMode0,
            cdal::ids::ClientRemoteCatchActorComponent::UpdateTimedStates,
            cdal::ids::PhysicsBody::IntegratePosition_PositionRead,
            cdal::ids::ClientRemoteCatchActorComponent::UpdateTimedStates_Branch,
            cdal::ids::Targeting::UpdateKeyBuckets_Callee,
            cdal::ids::pa::uiCommonScript::UIGamePlayControlRootWorldMap::Slot115_Callee,
            cdal::ids::Actor::IsInBattle,
            cdal::ids::ConditionData_CheckBossBattle::Evaluate,
            cdal::ids::ConditionData_IsGround::Evaluate,
            cdal::ids::ClientActor::Slot49,
            cdal::ids::pa::ClientRemoteCatchActorComponent::Slot33,
            cdal::ids::Unclassified::SystemPointerBlock_E8,
            cdal::ids::CharacterStaticStatus::Table,
            cdal::ids::CharacterStaticStatus::Lookup,
            cdal::ids::pa::ClientRemoteCatchActorComponent::vftable,
            cdal::ids::Actor::IsGrounded,
            cdal::ids::pa::ClientActor::vftable,
            cdal::ids::pa::CommonActor::vftable,
            cdal::ids::pa::ConditionData_IsGround::vftable,
            cdal::ids::ClientActorRegistry::LookupByUid,
            cdal::ids::pa::CompareTargetParameter::Construct,
            cdal::ids::ClientRemoteCatchActorComponent::ClearTraversalLane,
            cdal::ids::IndexedCatchState::Clear,
            cdal::ids::CharacterMovement::DispatchSolveMode,
            cdal::ids::CharacterMovement::MotionBodyChain,
            cdal::ids::CharacterMovement::MotionRootChain,
            cdal::ids::PhysicsBody::IntegratePosition_MotionBranch,
            cdal::ids::ActorComponents::RemoteCatch,
            cdal::ids::ClientRemoteCatchActorComponent::Owner,
            cdal::ids::ClientCharacterControlActorComponent::Movement,
            cdal::ids::ActorMovement::Physics,
            cdal::ids::ClientActorManager::ControlRoster,
            cdal::ids::ClientActorManager::ControlRosterCount,
            cdal::ids::ClientActorManager::ControlRosterCapacity,
            cdal::ids::SystemPointerBlock::UiPhaseManager,
            cdal::ids::UiPhaseManager::ActiveMode,
            cdal::ids::UiPhaseManager::PendingModes,
            cdal::ids::UiPhaseManager::PendingSubmodes,
            cdal::ids::UiPhaseManager::DirtyFlag,
            cdal::ids::UiPhaseManager::QueueCount,
            cdal::ids::Actor::Components,
            cdal::ids::ActorComponents::Status,
            cdal::ids::ActorComponents::CharacterControl,
            cdal::ids::CommonStatusActorComponent::CharacterInfoRow,
            cdal::ids::ClientRemoteCatchActorComponent::IndexedCatchPhase,
            cdal::ids::ClientRemoteCatchActorComponent::IndexedCatchStateStride,
            cdal::ids::UiPhaseManager::CurrentScreen,
            cdal::ids::CharacterTransfer::Request,
            cdal::ids::pa::ClientActorManager::Slot5,
            cdal::ids::pa::ClientActorManager::UpdateActorPhase},&error)) return false;
        if (!trigger.require({
            cdal::ids::Unclassified::ActorVerticalSpeedUpdate,
            cdal::ids::ConditionData_CheckActionSkillKey::Evaluate,
            cdal::ids::AnimationInfo::ReadBinary,
            cdal::ids::ActionChartPackage::LoadBinary,
            cdal::ids::ActorAction::CollectJumpState,
            cdal::ids::ActorAction::PublishJumpState_FirstCall,
            cdal::ids::ActorAction::PublishJumpState_SecondCall,
            cdal::ids::AnimationInfo::ResolveRecordClip,
            cdal::ids::ActorAction::JumpGate,
            cdal::ids::ActorAction::JumpVector,
            cdal::ids::ActionChartPackage::DecodeActionMetadata},&error)) return false;
        const PublicSite sites[]{
            {cdal::ids::WorldSystem::sInstance,"WorldSystem::sInstance",CDAL_KIND_DATA,kActorRoot},
            {cdal::ids::pa::ClientChildOnlyInGameActor::vftable,"pa::ClientChildOnlyInGameActor::vftable",CDAL_KIND_VTABLE,kClientChildOnlyInGameActorVtable},
            {cdal::ids::PhysicsBody::IntegratePosition_Delta,"PhysicsBody::IntegratePosition_Delta",CDAL_KIND_CODE,kAddition},
            {cdal::ids::PhysicsBody::IntegratePosition_Write,"PhysicsBody::IntegratePosition_Write",CDAL_KIND_CODE,kWriter},
            {cdal::ids::PhysicsBody::IntegratePosition,"PhysicsBody::IntegratePosition",CDAL_KIND_FUNCTION,kLocomotion},
            {cdal::ids::pa::ClientUserActor::vftable,"pa::ClientUserActor::vftable",CDAL_KIND_VTABLE,kClientUserActorVtable},
            {cdal::ids::pa::ClientActorManager::vftable,"pa::ClientActorManager::vftable",CDAL_KIND_VTABLE,kManager},
            {cdal::ids::ClientUserActor::ControlledActorOffset,"ClientUserActor::ControlledActorOffset",CDAL_KIND_OFFSET,kUserControlled},
            {cdal::ids::WorldSystem::ActorManager,"WorldSystem::ActorManager",CDAL_KIND_OFFSET,kWorldManager},
            {cdal::ids::ClientActorManager::ControlledActor,"ClientActorManager::ControlledActor",CDAL_KIND_OFFSET,kManagerDefault},
            {cdal::ids::CharacterMovement::SolveMotion,"CharacterMovement::SolveMotion",CDAL_KIND_FUNCTION,kStepper},
            {cdal::ids::pa::ClientNormalInGameActor::vftable,"pa::ClientNormalInGameActor::vftable",CDAL_KIND_VTABLE,kClientNormalInGameActorVtable},
            {cdal::ids::UiPhaseManager::ProcessTransitions,"UiPhaseManager::ProcessTransitions",CDAL_KIND_FUNCTION,kModeSwitch},
            {cdal::ids::PhysicsBody::IntegratePosition_CopyStep,"PhysicsBody::IntegratePosition_CopyStep",CDAL_KIND_CODE,kDelta},
            {cdal::ids::CharacterMovement::SolveMode0,"CharacterMovement::SolveMode0",CDAL_KIND_FUNCTION,kContactDispatch},
            {cdal::ids::ClientRemoteCatchActorComponent::UpdateTimedStates,"ClientRemoteCatchActorComponent::UpdateTimedStates",CDAL_KIND_FUNCTION,kAxiomUpdateLane},
            {cdal::ids::PhysicsBody::IntegratePosition_PositionRead,"PhysicsBody::IntegratePosition_PositionRead",CDAL_KIND_CODE,kMotionDestination},
            {cdal::ids::ClientRemoteCatchActorComponent::UpdateTimedStates_Branch,"ClientRemoteCatchActorComponent::UpdateTimedStates_Branch",CDAL_KIND_CODE,kAxiomDelay},
            {cdal::ids::Targeting::UpdateKeyBuckets_Callee,"Targeting::UpdateKeyBuckets_Callee",CDAL_KIND_FUNCTION,kBossEngagement},
            {cdal::ids::pa::uiCommonScript::UIGamePlayControlRootWorldMap::Slot115_Callee,"pa::uiCommonScript::UIGamePlayControlRootWorldMap::Slot115_Callee",CDAL_KIND_FUNCTION,kDefaultActorAndAcquire},
            {cdal::ids::Actor::IsInBattle,"Actor::IsInBattle",CDAL_KIND_FUNCTION,kBossEligibilityAndActorTypeTable},
            {cdal::ids::ConditionData_CheckBossBattle::Evaluate,"ConditionData_CheckBossBattle::Evaluate",CDAL_KIND_FUNCTION,kBossCheck},
            {cdal::ids::ConditionData_IsGround::Evaluate,"ConditionData_IsGround::Evaluate",CDAL_KIND_FUNCTION,kGroundedDispatchRelay},
            {cdal::ids::ClientActor::Slot49,"ClientActor::Slot49",CDAL_KIND_FUNCTION,kGeneralSelector},
            {cdal::ids::pa::ClientRemoteCatchActorComponent::Slot33,"pa::ClientRemoteCatchActorComponent::Slot33",CDAL_KIND_FUNCTION,kAxiomComponentUpdate},
            {cdal::ids::Unclassified::SystemPointerBlock_E8,"Unclassified::SystemPointerBlock_E8",CDAL_KIND_DATA,kUiRoot},
            {cdal::ids::CharacterStaticStatus::Table,"CharacterStaticStatus::Table",CDAL_KIND_DATA,kCharacterInfo},
            {cdal::ids::CharacterStaticStatus::Lookup,"CharacterStaticStatus::Lookup",CDAL_KIND_FUNCTION,kCharacterInfoLookup},
            {cdal::ids::pa::ClientRemoteCatchActorComponent::vftable,"pa::ClientRemoteCatchActorComponent::vftable",CDAL_KIND_VTABLE,kAxiomVtable},
            {cdal::ids::Actor::IsGrounded,"Actor::IsGrounded",CDAL_KIND_FUNCTION,kGroundedPredicate},
            {cdal::ids::pa::ClientActor::vftable,"pa::ClientActor::vftable",CDAL_KIND_VTABLE,kClientActorVtable},
            {cdal::ids::pa::CommonActor::vftable,"pa::CommonActor::vftable",CDAL_KIND_VTABLE,kCommonActorVtable},
            {cdal::ids::pa::ConditionData_IsGround::vftable,"pa::ConditionData_IsGround::vftable",CDAL_KIND_VTABLE,kGroundTable},
            {cdal::ids::ClientActorRegistry::LookupByUid,"ClientActorRegistry::LookupByUid",CDAL_KIND_FUNCTION,kRegistry},
            {cdal::ids::pa::CompareTargetParameter::Construct,"pa::CompareTargetParameter::Construct",CDAL_KIND_FUNCTION,kCompareTargetCtor},
            {cdal::ids::ClientRemoteCatchActorComponent::ClearTraversalLane,"ClientRemoteCatchActorComponent::ClearTraversalLane",CDAL_KIND_FUNCTION,kAxiomClearLane},
            {cdal::ids::IndexedCatchState::Clear,"IndexedCatchState::Clear",CDAL_KIND_FUNCTION,kCatchStateClear},
            {cdal::ids::CharacterMovement::DispatchSolveMode,"CharacterMovement::DispatchSolveMode",CDAL_KIND_FUNCTION,kDispatchSolveMode},
            {cdal::ids::CharacterMovement::MotionBodyChain,"CharacterMovement::MotionBodyChain",CDAL_KIND_FUNCTION,kMotionBodyChain},
            {cdal::ids::CharacterMovement::MotionRootChain,"CharacterMovement::MotionRootChain",CDAL_KIND_FUNCTION,kMotionRootChain},
            {cdal::ids::PhysicsBody::IntegratePosition_MotionBranch,"PhysicsBody::IntegratePosition_MotionBranch",CDAL_KIND_CODE,kMotion},
            {cdal::ids::ActorComponents::RemoteCatch,"ActorComponents::RemoteCatch",CDAL_KIND_OFFSET,kPartsCatch},
            {cdal::ids::ClientRemoteCatchActorComponent::Owner,"ClientRemoteCatchActorComponent::Owner",CDAL_KIND_OFFSET,kCatchOwner},
            {cdal::ids::ClientCharacterControlActorComponent::Movement,"ClientCharacterControlActorComponent::Movement",CDAL_KIND_OFFSET,kControlMovement},
            {cdal::ids::ActorMovement::Physics,"ActorMovement::Physics",CDAL_KIND_OFFSET,kMovementPhysics},
            {cdal::ids::ClientActorManager::ControlRoster,"ClientActorManager::ControlRoster",CDAL_KIND_OFFSET,kRosterArray},
            {cdal::ids::ClientActorManager::ControlRosterCount,"ClientActorManager::ControlRosterCount",CDAL_KIND_OFFSET,kRosterCount},
            {cdal::ids::ClientActorManager::ControlRosterCapacity,"ClientActorManager::ControlRosterCapacity",CDAL_KIND_OFFSET,kRosterCapacity},
            {cdal::ids::SystemPointerBlock::UiPhaseManager,"SystemPointerBlock::UiPhaseManager",CDAL_KIND_OFFSET,kUiManager},
            {cdal::ids::UiPhaseManager::ActiveMode,"UiPhaseManager::ActiveMode",CDAL_KIND_OFFSET,kUiActive},
            {cdal::ids::UiPhaseManager::PendingModes,"UiPhaseManager::PendingModes",CDAL_KIND_OFFSET,kUiPendingModes},
            {cdal::ids::UiPhaseManager::PendingSubmodes,"UiPhaseManager::PendingSubmodes",CDAL_KIND_OFFSET,kUiPendingSubmodes},
            {cdal::ids::UiPhaseManager::DirtyFlag,"UiPhaseManager::DirtyFlag",CDAL_KIND_OFFSET,kUiDirty},
            {cdal::ids::UiPhaseManager::QueueCount,"UiPhaseManager::QueueCount",CDAL_KIND_OFFSET,kUiQueue},
            {cdal::ids::Actor::Components,"Actor::Components",CDAL_KIND_OFFSET,kActorParts},
            {cdal::ids::ActorComponents::Status,"ActorComponents::Status",CDAL_KIND_OFFSET,kPartsStatus},
            {cdal::ids::ActorComponents::CharacterControl,"ActorComponents::CharacterControl",CDAL_KIND_OFFSET,kPartsController},
            {cdal::ids::CommonStatusActorComponent::CharacterInfoRow,"CommonStatusActorComponent::CharacterInfoRow",CDAL_KIND_OFFSET,kCharacterRow},
            {cdal::ids::ClientRemoteCatchActorComponent::IndexedCatchPhase,"ClientRemoteCatchActorComponent::IndexedCatchPhase",CDAL_KIND_OFFSET,kAxiomLane},
            {cdal::ids::ClientRemoteCatchActorComponent::IndexedCatchStateStride,"ClientRemoteCatchActorComponent::IndexedCatchStateStride",CDAL_KIND_OFFSET,kAxiomLaneStride},
            {cdal::ids::UiPhaseManager::CurrentScreen,"UiPhaseManager::CurrentScreen",CDAL_KIND_OFFSET,kUiSubmode},
            {cdal::ids::CharacterTransfer::Request,"CharacterTransfer::Request",CDAL_KIND_FUNCTION,kCharacterTransfer},
            {cdal::ids::pa::ClientActorManager::Slot5,"pa::ClientActorManager::Slot5",CDAL_KIND_FUNCTION,kManagerLookup},
            {cdal::ids::pa::ClientActorManager::UpdateActorPhase,"pa::ClientActorManager::UpdateActorPhase",CDAL_KIND_FUNCTION,kActorPhase},
            {cdal::ids::Unclassified::ActorVerticalSpeedUpdate,"Unclassified::ActorVerticalSpeedUpdate",CDAL_KIND_FUNCTION,kPublisher},
            {cdal::ids::ConditionData_CheckActionSkillKey::Evaluate,"ConditionData_CheckActionSkillKey::Evaluate",CDAL_KIND_FUNCTION,kEffectiveActionSlot},
            {cdal::ids::AnimationInfo::ReadBinary,"AnimationInfo::ReadBinary",CDAL_KIND_FUNCTION,kRecordDecode},
            {cdal::ids::ActionChartPackage::LoadBinary,"ActionChartPackage::LoadBinary",CDAL_KIND_FUNCTION,kActionPackageDecode},
            {cdal::ids::ActorAction::CollectJumpState,"ActorAction::CollectJumpState",CDAL_KIND_FUNCTION,kNativeCollector},
            {cdal::ids::ActorAction::PublishJumpState_FirstCall,"ActorAction::PublishJumpState_FirstCall",CDAL_KIND_CODE,kFirstCall},
            {cdal::ids::ActorAction::PublishJumpState_SecondCall,"ActorAction::PublishJumpState_SecondCall",CDAL_KIND_CODE,kSecondCall},
            {cdal::ids::AnimationInfo::ResolveRecordClip,"AnimationInfo::ResolveRecordClip",CDAL_KIND_FUNCTION,kRecordClipResolver},
            {cdal::ids::ActorAction::JumpGate,"ActorAction::JumpGate",CDAL_KIND_FUNCTION,kNativeJumpGate},
            {cdal::ids::ActorAction::JumpVector,"ActorAction::JumpVector",CDAL_KIND_FUNCTION,kNativeJumpVector},
            {cdal::ids::ActionChartPackage::DecodeActionMetadata,"ActionChartPackage::DecodeActionMetadata",CDAL_KIND_FUNCTION,kActionMetadataDecode}
        };
        for (const auto& site:sites)
            if (!site.Resolve(base,error)) return false;
        if (!ValidFields()) {
            error="Inconsistent CDAL control or traversal fields";
            return false;
        }
        data.BindImage(base);
        data.palm=true;
        data.sites.palm={uint32_t(kFirstCall),uint32_t(kSecondCall)};
        data.sites.palmReturnSites={uint32_t(kFirstCall+5),uint32_t(kSecondCall+5)};
        if (!data.Check()) {error="Native entry or call relationship mismatch";return false;}
        return true;
    }
    using Callback=cdal::hooks::MidHook::Callback;
    bool Install(HookGroup& group,const Contracts& data,Callback motion,Callback publisher) {
        if (!data.Check()) {error="Native contract changed";return false;}
        const auto at=data.base+kMotion;
        if (cdal::address(cdal::ids::PhysicsBody::IntegratePosition_MotionBranch)!=at) {error="Changed CDAL motion address";return false;}
        group.motion=cdal::hooks::MidHook::create(cdal::ids::PhysicsBody::IntegratePosition_MotionBranch,motion,{owner,0},&error);
        bool ok=group.motion && group.first.Observe(at,motionEntry.size()) && Entry(at,motionEntry);
        if (ok && data.Edges() &&
            cdal::address(cdal::ids::Unclassified::ActorVerticalSpeedUpdate)==data.base+kPublisher &&
            Entry(data.base+kPublisher,publishEntry)) {
            group.publish=cdal::hooks::MidHook::create(cdal::ids::Unclassified::ActorVerticalSpeedUpdate,publisher,{owner,0},&error);
            ok=group.publish && group.second.Observe(data.base+kPublisher,publishEntry.size()) &&
                Entry(data.base+kPublisher,publishEntry);
        } else ok=false;
        if (!ok || !group.StillOwned() || !data.DependenciesMatch()) {
            group.Reset();
            if (error.empty()) error="Hook or original bytes refused";
            return false;
        }
        return true;
    }
};
}
