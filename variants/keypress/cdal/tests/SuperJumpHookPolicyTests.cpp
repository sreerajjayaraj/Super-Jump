#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

#include "../source/SuperJumpHookPolicy.h"

using superjump::DeltaInstallDecision;
using superjump::DecideDeltaInstall;

int main() {
    assert(DecideDeltaInstall(true, false, true, true, false) ==
           DeltaInstallDecision::KeepWaiting);
    assert(DecideDeltaInstall(true, false, true, true, true) ==
           DeltaInstallDecision::FailClosed);
    assert(DecideDeltaInstall(false, true, true, true, false) ==
           DeltaInstallDecision::InstallChain);
    assert(DecideDeltaInstall(false, false, true, true, false) ==
           DeltaInstallDecision::FailClosed);
    assert(DecideDeltaInstall(true, false, false, true, false) ==
           DeltaInstallDecision::KeepWaiting);
    assert(DecideDeltaInstall(true, false, false, true, true) ==
           DeltaInstallDecision::InstallDirect);
    return 0;
}
