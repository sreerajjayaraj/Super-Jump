#ifdef NDEBUG
#undef NDEBUG
#endif
#define SUPERJUMP_TESTING
#include "SuperJump.cpp"
#include <cassert>
#include <cstdio>

// All inputs are synthetic. The host, CDAL and controller are never started.
// The production epoch checks, queue and motion callback run unmodified.
namespace {
constexpr uintptr_t playerBody=0x50000;
GuardDecision scene;
JumpSample observe() {
    AcquireSRWLockExclusive(&g_eligibilityLock);
    const auto result=SampleJumpLocked(EvaluateBoostEligibility());
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    return result;
}

void startGrounded() {
    assert(!FramesLeft());
    ReportDelivery();
    assert(!g_report.requested);
    g_enabled.store(true);
    g_testForeground=1;
    g_boostFrames=5;
    g_boostY=40.f;
    g_traversalProfileValid=true;
    g_traversalEpoch={};
    g_epochInvalidateRequested=0;
    g_deltaBody=0;
    scene={};
    scene.ui.state=superjump::context::UiState::Gameplay;
    scene.encounter.state=superjump::boss::State::Inactive;
    scene.ui.world_root=scene.encounter.world_root=scene.native.root=0x10000;
    scene.encounter.context=scene.native.context=0x20000;
    scene.encounter.player=scene.native.actor=0x30000;
    scene.encounter.player_uid=scene.native.uid=42;
    scene.native.frame_body=playerBody;
    scene.native.valid=true;
    scene.native.grounded=true;
    scene.native.lane0=scene.native.lane1=7;
    g_fixtureSample=&scene;
    const auto s=observe();
    assert(s.valid && s.grounded && !s.Airborne());
}
void request() {
    startGrounded();
    scene.native.grounded=false;
    const auto s=observe();
    assert(s.Airborne());
    assert(QueueBoost(s.generation,true));
    assert(FramesLeft()==5);
    assert(!QueueBoost(s.generation,true)); // A busy request cannot be refilled.
}
void frame(bool boost,uintptr_t body=playerBody,uintptr_t displacement=0x90) {
    float delta[]={-0.1f,0.004f,0.32f,1.0f};
    SetLastError(77);
    ConsumeBoostFrame(delta,body,body+displacement);
    assert(GetLastError()==77);
    assert(delta[0]==-0.1f && delta[2]==0.32f && delta[3]==1.0f);
    assert(delta[1]==(boost?40.f:0.004f));
}
void overlap() {
    const auto n=FramesLeft();
    const auto until=g_nextDeadline;
    const auto gen=g_cancelGeneration;
    AcquireSRWLockExclusive(&g_eligibilityLock);
    std::thread other([] { frame(false); });
    other.join();
    ReleaseSRWLockExclusive(&g_eligibilityLock);
    assert(g_nextDeadline==until && FramesLeft()==n && gen==g_cancelGeneration);
}

void contact() {
    startGrounded();
    frame(false); // A valid nonzero vertical sample on the ground.
    auto s=observe();
    assert(s.deltaValid && s.delta.y!=0 && !s.Airborne());
    assert(!QueueBoost(s.generation,true));
    scene.native.grounded=false;
    g_lastDelta.y=0.f;
    s=observe();
    assert(s.Airborne() && s.deltaValid && s.delta.y==0.f);
    g_deltaAt-=101;
    s=observe();
    assert(s.Airborne() && !s.deltaValid);
    g_deltaBody=0;
    s=observe();
    assert(s.Airborne() && !s.deltaValid);
    scene.native.grounded=true; // Landed in the configured fire delay.
    assert(!QueueBoost(s.generation,true));
    scene.native.grounded=false;
    scene.native.uid=scene.encounter.player_uid=84;
    assert(!QueueBoost(s.generation,true));
    assert(!observe().Airborne()); // New actor needs its own grounded epoch.
    startGrounded();
    scene.native.valid=false;
    assert(!observe().Airborne() && !QueueBoost(g_cancelGeneration,true));
    startGrounded();
    assert(QueueBoost(g_cancelGeneration,false)); // User setting allows grounded second press.
    frame(true);
    StopDelivery("test-end");
    ReportDelivery();
    std::puts("Contact passed: zero, missing and stale dy in air, nonzero on ground, unknown actor, landing and optional ground mode");
}

void delivery() {
    // The previous run ended bursts at 3,3,5,5,1,1,1. Insert a lock collision
    // after each partial count. No timing or ground flag is inferred from the log.
    const unsigned delivered=g_delivered.load(), skipped=g_deferredFrames.load();
    for(int previous:{3,3,5,5,1,1,1}) {
        request();
        frame(false,playerBody+0x2000);
        frame(false,playerBody,0x80);
        const unsigned first=g_delivered.load();
        for(int i=0;i<5;++i) {
            if(i==previous) overlap();
            assert(FramesLeft()==5-i);
            frame(true);
            assert(FramesLeft()==4-i);
        }
        frame(false);
        assert(g_delivered.load()-first==5);
        ReportDelivery();
        assert(!g_report.requested);
    }
    assert(g_delivered.load()-delivered==35 && g_deferredFrames.load()-skipped==5);
    std::puts("Seven synthetic requests, 35/35 applied, five deferred, no spill to frame six");
    request();
    const unsigned first=g_delivered.load();
    for(int i=0;i<5;++i) {
        overlap();overlap();overlap();
        frame(true);
    }
    assert(g_delivered.load()==first+5);
    ReportDelivery();
    startGrounded();
    g_boostY=7.5f; g_boostFrames=2;
    scene.native.grounded=false;
    assert(QueueBoost(g_cancelGeneration,true));
    g_boostY=50; g_boostFrames=9;
    for(int i=0;i<2;++i) {
        float values[4]{};
        ConsumeBoostFrame(values,playerBody,playerBody+0x90);
        assert(values[1]==7.5f);
    }
    frame(false);
    ReportDelivery();
    std::puts("Repeated collisions and per-request strength/count snapshot passed");
}

void edges() {
    g_doubleJumpWindowMs=900;g_doubleJumpCooldownMs=900;g_doubleJumpFireDelayMs=40;
    g_firstPressAirborneGraceMs=120;g_requireGroundedFirstPress=true;g_requireAirborneSecondPress=true;
    for(unsigned scenario=0;scenario<12;++scenario) {
        superjump::PendingActivation a{};
        DWORD cooldown{},ui{},air{};
        bool previous=false;
        auto step=[&](DWORD now,bool pressed,bool grounded,DWORD airMs,bool blocked=false,bool axiom=false) {
            JumpSample j{}; j.valid=!blocked; j.grounded=grounded;
            j.deltaValid=scenario!=2;
            j.delta.y=scenario==0?0.1f:scenario==1?0.f:-0.1f;
            const bool edge=pressed && !previous; previous=pressed;
            return AdvancePressPair(a,j,now,airMs,pressed,edge,axiom,blocked,"test",cooldown,ui,air);
        };
        assert(!step(1000,true,scenario!=4 && scenario!=10,scenario==10?120:121));
        assert(!step(1090,scenario==5,false,90,scenario==6));
        const DWORD press=scenario==3?1901:scenario==11?1900:1300;
        assert(!step(press,true,scenario==7,press-1000,false,scenario==8));
        assert(!step(press+39,true,scenario==9,press-961));
        const bool expected=scenario<=2 || scenario==10 || scenario==11;
        assert(step(press+40,true,false,press-960)==expected);
        assert(!step(press+41,true,false,press-959));
        assert(!step(press+100,false,true,0));
        assert(!step(press+200,true,true,0));
        if(expected) assert(!a.armed);
    }
    std::puts("Press pairs verified for ascent, apex, descent, grace/window bounds, held input, UI, Axiom, ground, delay and cooldown");
}
void stops() {
    for(int cause=0;cause<11;++cause) {
        request();
        frame(true);
        overlap();
        const auto count=g_delivered.load();
        switch(cause) {
        case 0: g_testForeground=0;break;
        case 1: scene.native.grounded=true;break;
        case 2: scene.native.uid=scene.encounter.player_uid=98;break;
        case 3: scene.encounter.state=superjump::boss::State::Active;break;
        case 4: scene.ui.state=superjump::context::UiState::Prohibited;break;
        case 5: scene.native.lane0=2;break;
        case 6: scene.native.valid=false;break;
        case 7: g_enabled.store(false);break;
        case 8: g_nextDeadline=GetTickCount64()-1;break;
        case 9: scene.native.frame_body=playerBody+0x800;break;
        case 10: g_nextDeadline=GetTickCount64()-1; ReportDelivery();break;
        }
        frame(false);
        assert(FramesLeft()==0);
        ReportDelivery();
        startGrounded();
        scene.native.grounded=false;
        frame(false);
        assert(g_delivered.load()==count);
    }
    std::puts("Focus, landing, actor, boss, UI, Axiom, invalid traversal, disable, timeout and body changes cancel safely");
}
}

int main(int argc,char** argv) {
    assert(argc==2);
    if(!strcmp(argv[1],"contact")) contact();
    else if(!strcmp(argv[1],"delivery")) {
        g_log.open("doublejump-requests.log");
        assert(g_log.is_open());
        delivery();
        g_log.close();
    }
    else if(!strcmp(argv[1],"stops")) stops();
    else if(!strcmp(argv[1],"edges")) edges();
    else return 1;
}
