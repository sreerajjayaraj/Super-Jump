#ifdef NDEBUG
#undef NDEBUG
#endif
#define SUPERJUMP_TESTING
#include "SuperJumpContextGuard.h"
#include "SuperJumpTraversalNativeProfile.h"
#include "SuperJumpHostPolicy.h"
#include "SuperJumpInputPolicy.h"
#include <xinput.h>
#include <array>
#include "ForegroundInput.inc"
#include <cassert>
namespace {
int calls=0;
SHORT WINAPI Key(int key) { assert(key==0x41); ++calls; return SHORT(0x8000); }
DWORD WINAPI Controller(DWORD, XINPUT_STATE*) { ++calls; return ERROR_DEVICE_NOT_CONNECTED; }
}
int main() {
    using namespace superjump;
    assert(host::IsGameName(L"C:/bin64/CrimsonDesert.exe") && host::IsGameName(L"CRIMSONDESERT.EXE"));
    assert(!host::IsGameName(L"C:/CrimsonDesert.exe/other.exe"));
    assert(!host::IsGameName(L"CrimsonDesert.exe.bak") && !host::IsGameName(L"XCrimsonDesert.exe"));
    cdinput::g_testKeyboardPoll=Key; cdinput::g_testControllerPoll=Controller;
    g_testForeground=0;
    assert(!cdinput::KbDown(0x41) && !cdinput::XInputButtons() && !calls);
    g_testForeground=1;
    assert(!cdinput::KbDown(0) && cdinput::KbDown(0x41) && calls==1);
    g_testForeground=0;
    assert(!cdinput::KbDown(0x41) && calls==1);
    context::UiResult ui{}; boss::Result encounter{};
    ui.world_root=encounter.world_root=0x10000; ui.state=context::UiState::Gameplay;
    encounter.state=boss::State::Inactive;
    assert(!context::BlocksBoost(ui,encounter,true,false));
    assert(context::BlocksBoost(ui,encounter,false,false));
    encounter.state=boss::State::Active;
    assert(context::BlocksBoost(ui,encounter,true,false));
    encounter.state=boss::State::Inactive; ui.state=context::UiState::Prohibited;
    assert(context::BlocksBoost(ui,encounter,true,false));
    traversal::Epoch epoch{}; traversal::Snapshot actor{};
    actor.valid=true;actor.grounded=true;actor.frame_body=0x20000;actor.actor=0x10000;
    actor.uid=41;actor.lane0=actor.lane1=7;
    assert(traversal::Allows(epoch,actor,true));
    actor.grounded=false;
    assert(traversal::Allows(epoch,actor,true));
    actor.uid++;
    assert(!traversal::Allows(epoch,actor,true));
    actor.grounded=true;
    assert(traversal::Allows(epoch,actor,true));
    actor.lane1=1;
    assert(!traversal::Allows(epoch,actor,true));
    actor.grounded=false;actor.lane1=7;
    assert(!traversal::Allows(epoch,actor,true));
}
