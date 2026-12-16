#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../double-jump/source/DoubleJumpStartup.h"
static void check(int delay,unsigned work,unsigned suspension,bool ok,unsigned expectedWait) {
    std::uint64_t now=10000;
    unsigned resolves=0,reports=0,sleeps=0;
    const bool result=superjump::startup::ResolveBeforeDelay(delay,[&]{return now;},
        [&](unsigned ms) {
            assert(resolves==1 && reports==1 && ms==expectedWait);
            ++sleeps;
            now+=ms+suspension;
        },[&] {
            assert(!sleeps && !reports);
            ++resolves; now+=work; return ok;
        },[&](std::uint64_t budget,std::uint64_t spent,unsigned remaining) {
            assert(resolves==1 && !sleeps && spent==work && remaining==expectedWait);
            assert(budget==static_cast<unsigned>(delay>0?delay:0));
            ++reports;
        });
    assert(result==ok && resolves==1 && reports==unsigned(ok));
    assert(sleeps==unsigned(expectedWait!=0));
    assert(now==10000+work+expectedWait+(expectedWait?suspension:0));
    std::printf("configured=%d resolve=%u wait=%u suspended=%u total=%llu success=%d\n",
                delay,work,expectedWait,suspension,now-10000,int(result));
}
int main() {
    check(3000,16,0,true,2984);
    check(3000,16,48263,true,2984);
    check(3000,48263,0,true,0);
    check(3000,3000,0,true,0);
    check(3000,1,0,false,0);
    check(-1,2,0,true,0);
    check(0,0,0,true,0);
}
