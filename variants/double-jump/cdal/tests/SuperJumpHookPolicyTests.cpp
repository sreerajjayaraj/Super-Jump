#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

#include "../source/SuperJumpHookPolicy.h"

using superjump::DeltaInstallDecision;
using superjump::DecideDeltaInstall;
using superjump::PostYieldDeltaSiteDecision;
using superjump::SelectPostYieldDeltaSite;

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
    assert(SelectPostYieldDeltaSite(true, false, true, true, true) ==
           PostYieldDeltaSiteDecision::UseCachedChain);
    assert(SelectPostYieldDeltaSite(true, true, false, true, true) ==
           PostYieldDeltaSiteDecision::FailClosed);
    assert(SelectPostYieldDeltaSite(true, true, false, false, true) ==
           PostYieldDeltaSiteDecision::UseCachedDirect);
    assert(SelectPostYieldDeltaSite(false, false, false, true, true) ==
           PostYieldDeltaSiteDecision::ResolveFresh);
    return 0;
}
