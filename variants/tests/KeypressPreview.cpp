#ifdef NDEBUG
#undef NDEBUG
#endif
#define SUPERJUMP_TESTING
#include "SuperJump.cpp"
#include <cassert>
#include <cstdio>
#include <filesystem>
namespace {
using Action=KeypressAction;
bool space=false,shift=false,c=false;
WORD buttons=0;
unsigned polls=0;
SHORT WINAPI Key(int vk) {
    ++polls;
    assert(vk==VK_SPACE || vk==VK_SHIFT || vk=='C');
    const bool down=vk==VK_SPACE?space:vk=='C'?c:shift;
    return down?SHORT(0x8000):0;
}
DWORD WINAPI Pad(DWORD index,XINPUT_STATE* state) {
    ++polls;
    if(index) return ERROR_DEVICE_NOT_CONNECTED;
    state->Gamepad.wButtons=buttons;
    return ERROR_SUCCESS;
}
void startup() {
    using namespace superjump::classic;
    const auto budget=IniInt("ChainYieldMs",45000);
    const auto period=IniInt("ChainProbeMs",100);
    assert(budget==45000 && period==100 && g_initDelayMs==3000);
    auto test=[&](int limit,int readyAt,bool known,bool expected,unsigned elapsed) {
        std::uint64_t clock=0;
        auto probe=[&] {
            if(!known) return StartupStage::Provider;
            return clock>=readyAt?StartupStage::Ready:StartupStage::Locomotion;
        };
        const bool result=AwaitMovement(limit,period,[&]{return clock;},
            [&](unsigned n){clock+=n;},probe,[](auto...){});
        assert(result==expected && clock==elapsed);
        std::printf("limit=%d provider_ready_ms=%d known=%d accepted=%d elapsed_ms=%u\n",
                    limit,readyAt,int(known),int(result),elapsed);
    };
    test(15000,17187,true,false,15000);
    test(budget,17187,true,true,17200);
    test(budget,22000,true,true,22000);
    test(budget,45000,true,true,45000);
    test(budget,45001,true,false,45000);
    test(budget,0,false,false,0);
    test(budget,0,true,true,0);
}
void input() {
    cdinput::g_testKeyboardPoll=Key;
    cdinput::g_testControllerPoll=Pad;
    g_testForeground=0;
    const auto off=ReadKeypressInput();
    assert(!polls && !off.key && !off.held);
    g_testForeground=1;
    KeypressState state{};
    auto step=[&](DWORD now,bool blocked=false,bool changed=false) {
        return state.Step(now,ReadKeypressInput(),blocked,changed);
    };
    assert(step(0)==Action::None);
    space=true;
    assert(step(100)==Action::None);
    shift=c=true;
    assert(step(120)==Action::None);
    space=false; step(130); space=true;
    assert(step(150)==Action::Keyboard);
    assert(step(500)==Action::None);
    CancelKeypressInput(state);
    assert(step(520)==Action::None);
    space=false;step(540);space=true;
    assert(step(550)==Action::Keyboard);
    assert(step(555,true)==Action::Context);
    assert(step(590)==Action::None);
    space=false;step(600);space=true;
    assert(step(750)==Action::Locked);
    shift=c=space=false;step(5000);
    buttons=XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_A;
    assert(step(5100)==Action::None && step(6599)==Action::None);
    assert(step(6600)==Action::Controller && step(9000)==Action::None);
    buttons=0;step(9010);
    buttons=0x1100;step(9020);
    assert(step(9700,false,true)==Action::None && step(12000)==Action::None);
    buttons=0;step(12050);
    buttons=0x1100;step(12060);buttons=0;step(12100);
    buttons=0x1100;step(12200);
    assert(step(13700)==Action::Locked && step(18000)==Action::None);
    buttons=0;step(18100);
    buttons=0x1100;step(18200);
    assert(step(19700)==Action::Controller);
    buttons=0;step(20000);
    buttons=0x1100;step(20100);
    auto swapped=ReadKeypressInput();swapped.slots=2;
    assert(state.Step(21600,swapped,false,false)==Action::None);
    assert(state.Step(23000,swapped,false,false)==Action::None);
    buttons=0;step(23100);
    buttons=0x1100;step(24000);buttons|=0x2000;
    assert(step(25500)!=Action::Controller && step(27000)!=Action::Controller);
    std::puts("Keyboard fresh edge, foreground, held keys, LB+A 1500 ms, controller lockout and ownership reset passed");
}
void delivery() {
    g_testForeground=1;
    g_log.open("keypress-requests.log");
    assert(g_log.is_open());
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
    auto sample=[] {
        AcquireSRWLockExclusive(&g_eligibilityLock);
        const auto s=SampleJumpLocked(EvaluateBoostEligibility());
        ReleaseSRWLockExclusive(&g_eligibilityLock);
        return s;
    };
    auto frame=[&](float x) {
        float delta[]={x,0.0f,0.f,1.f};
        ConsumeBoostFrame(delta,d.native.frame_body,d.native.frame_body+0x90);
        assert(delta[0]==x && delta[2]==0 && delta[3]==1);
        return delta[1];
    };
    assert(!StationaryForKeypress(sample()));
    frame(0.05f);
    assert(!StationaryForKeypress(sample()));
    frame(0.01f);
    const auto player=sample();
    assert(StationaryForKeypress(player));
    assert(QueueBoost(player.generation,false));
    for(int i=0;i<5;++i) {
        AcquireSRWLockExclusive(&g_eligibilityLock);
        std::thread collision([&]{assert(frame(0)==0);});
        collision.join();
        ReleaseSRWLockExclusive(&g_eligibilityLock);
        assert(FramesLeft()==5-i && frame(0)==40.f);
    }
    assert(frame(0)==0 && g_delivered.load()==5 && g_deferredFrames.load()==5);
    ReportDelivery();
    assert(QueueBoost(player.generation,false));
    d.native.lane0=1;
    assert(frame(0)==0 && !FramesLeft());
    ReportDelivery();
    d.native.lane0=7;
    assert(!QueueBoost(player.generation,false));
    const auto fresh=sample();
    assert(!QueueBoost(fresh.generation,false)); // invalidated sample
    frame(0);
    g_deltaAt-=101;
    assert(!QueueBoost(fresh.generation,false)); // stale
    frame(0);
    assert(QueueBoost(fresh.generation,false));
    g_testForeground=0;
    assert(frame(0)==0 && !FramesLeft());
    ReportDelivery();
    std::puts("Stationary gate, busy callbacks, five frames at 40.0, no sixth write, traversal and focus cancellation passed");
}
}
int main(int argc,char** argv) {
    assert(argc==3);
    SetKeypressIniDirectory(std::string(argv[2])+"\\");
    assert(std::filesystem::is_regular_file(g_iniPath));
    LoadConfig();
    assert(g_triggerMode==0 && g_enabled && g_boostFrames==5 && g_boostY==40.f);
    assert(g_controllerHoldMs==1500 && g_controllerIdleMs==500 && g_controllerLockoutMs==4000);
    assert(g_requireStationary && g_stationaryThresh==0.04f);
    if(!strcmp(argv[1],"startup")) startup();
    else if(!strcmp(argv[1],"input")) input();
    else if(!strcmp(argv[1],"delivery")) delivery();
    else return 1;
    std::printf("Keypress %s finished successfully\n",argv[1]);
}
