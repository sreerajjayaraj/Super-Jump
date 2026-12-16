#ifdef NDEBUG
#undef NDEBUG
#endif
#define SUPERJUMP_TESTING
#include "SuperJump.cpp"
#include <cassert>
#include <filesystem>
#include <cstdio>

int main(int argc,char** argv) {
    assert(argc==2);
    // Real process guard and cross-variant lease. No loaded game is required.
    assert(DllMain(GetModuleHandleW(nullptr),DLL_PROCESS_ATTACH,nullptr));
    assert(!g_ownModule && !g_variantMutex && !g_motionHook && !g_ready && !g_startedInGame);
    assert(AcquireVariantLease() && !AcquireVariantLease());
    CloseHandle(g_variantMutex);g_variantMutex=nullptr;
    const auto owner=ObserveOwners();
    for (const auto changed:{MovementOwners{1,owner.angels,owner.flyer},MovementOwners{owner.menu,1,owner.flyer},
                             MovementOwners{owner.menu,owner.angels,1}}) {
        assert(owner!=changed);
    }
    namespace chain=superjump::classic;
    auto delay=[](int maxMs,int stepMs,unsigned probeAt,unsigned total,bool accept,unsigned delayMs){
        std::uint64_t clock=0;
        unsigned sleeps=0;
        const bool ok=chain::AwaitMovement(maxMs,stepMs,[&]{return clock;},
            [&](unsigned wait){if(!sleeps++)assert(wait==delayMs);clock+=wait;},
            [&]{return clock>=probeAt?chain::StartupStage::Ready:chain::StartupStage::Traversal;},[](auto...){});
        assert(ok==accept && clock==total);
    };
    delay(45000,100,17187,17200,true,100);
    delay(45000,100,45000,45000,true,100);
    delay(45000,100,45001,45000,false,100);
    delay(150000,5000,300000,120000,false,1000);
    delay(31,-1,1000000,31,false,25);
    delay(-1,50,1,0,false,0);
    g_iniPath=std::string(argv[1]);
    assert(std::filesystem::is_regular_file(g_iniPath));
    LoadConfig();
    assert(g_boostY==40.f && g_boostFrames==5 && !g_animCrouch);
#ifdef KEYPRESS_VARIANT
    assert(g_triggerMode==0);
    g_log.open("keypress-parity.log");
#else
    assert(g_triggerMode==1 && g_firstPressAirborneGraceMs==120 && g_doubleJumpFireDelayMs==40);
    g_log.open("doublejump-parity.log");
#endif
    g_testForeground=1;
    GuardDecision d{};
    d.native.valid=true;
    d.native.grounded=true;
    d.native.root=d.encounter.world_root=d.ui.world_root=0x11000;
    d.native.context=d.encounter.context=0x21000;
    d.native.actor=d.encounter.player=0x31000;
    d.native.uid=d.encounter.player_uid=52;
    d.native.frame_body=0x41000;
    d.native.lane0=d.native.lane1=7;
    d.ui.state=superjump::context::UiState::Gameplay;
    d.encounter.state=superjump::boss::State::Inactive;
    g_traversalProfileValid=true;
    g_fixtureSample=&d;
    auto frame=[&](int offset=0){
        float values[]{0.0f,0.25f,0.0f,1.f};
        ConsumeBoostFrame(values,d.native.frame_body,d.native.frame_body+0x90+offset);
        assert(values[0]==0 && values[2]==0 && values[3]==1);
        return values[1];
    };
    assert(!RefreshBoostContext());
    assert(frame()==0.25f);
    g_boostFrames=3;
    g_boostY=6.75f;
    assert(QueueBoost(g_cancelGeneration,false,"parity"));
    assert(frame()==6.75f);
    LoadConfig();
    assert(g_boostFrames==5 && g_boostY==40.f);
    assert(frame(4)==0.25f && FramesLeft()==2);
    const auto deadline=g_nextDeadline;
    AcquireSRWLockExclusive(&g_eligibilityLock);
    std::thread busy([&]{for(int i=0;i<15;++i) assert(frame()==0.25f);});
    busy.join();
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    assert(g_nextDeadline==deadline && FramesLeft()==2);
    assert(frame()==6.75f && frame()==6.75f && frame()==0.25f && g_delivered==3 && g_deferredFrames==15);
    ReportDelivery();
    assert(QueueBoost(g_cancelGeneration,false,"timeout"));
    assert(frame()==40.f);
    g_nextDeadline=GetTickCount64()-1;
    ReportDelivery();
    assert(!FramesLeft() && frame()==0.25f && g_delivered==4);
    assert(QueueBoost(g_cancelGeneration,false,"swap"));
    ++d.native.uid; ++d.encounter.player_uid;
    assert(frame()==0.25f && !FramesLeft());
    ReportDelivery();
    std::puts("PASS host refusal, lease, owner comparison, startup bounds, dedicated preset, 3/3 with live reload and 15 deferrals, expired progress, actor swap");
}
