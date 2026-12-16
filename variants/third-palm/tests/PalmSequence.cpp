#ifdef NDEBUG
#undef NDEBUG
#endif
#include "PalmPolicy.h"
#include <cassert>
#include <initializer_list>
using namespace superjump::palm;
int main() {
    const Identity kliff{1,2,3,4,5,6,7,8,1,1};
    auto replay=[&](unsigned test) {
        Policy p;
        p.ObserveContext({kliff,100,true,true,true,Action::Ground});
        assert(!p.OnNative({kliff,101,1,true,true,Action::InitialJump,true},101));
        assert(!p.OnNative({kliff,102,2,true,true,Action::Palm1,false},102));
        auto actor=kliff;
        if(test==1) actor.actor++;
        if(test==2) p.ObserveContext({kliff,103,true,false,false,Action::Palm1});
        if(test==3) p.ObserveContext({kliff,103,true,true,false,Action::OtherAir});
        if(test==4) p.ObserveContext({kliff,103,true,true,true,Action::Ground});
        assert(!p.OnNative({actor,104,3,test!=5,test!=6,Action::Palm2,test==7},104));
        bool won=p.OnNative({kliff,105,4,true,true,Action::Palm3,false},test==8?160:105);
        assert(won==(test==0));
        assert(!p.OnNative({kliff,106,5,true,true,Action::Palm3,false},106));
    };
    for(unsigned i=0;i<=8;i++) replay(i);
    for(auto action : {Action::Flight,Action::Fall,Action::GroundPalm,Action::OtherAir,Action::Freeclimb}) {
        for(int interruption=0;interruption<3;++interruption) {
            Policy p;
            p.ObserveContext({kliff,100,true,true,true,Action::Ground});
            assert(!p.OnNative({kliff,101,1,true,true,Action::InitialJump,true},101));
            if(interruption==0) p.ObserveContext({kliff,102,true,true,false,action});
            assert(!p.OnNative({kliff,103,2,true,true,Action::Palm1,false},103));
            if(interruption==1) p.ObserveContext({kliff,104,true,true,false,action});
            assert(!p.OnNative({kliff,105,3,true,true,Action::Palm2,false},105));
            if(interruption==2) p.ObserveContext({kliff,106,true,true,false,action});
            assert(!p.OnNative({kliff,107,4,true,true,Action::Palm3,false},107));
        }
    }
    assert(Route(4)==Mode::DoubleJump && Route(6)==Mode::DoubleJump && Route(1)==Mode::Palm);
}
