#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/Delivery.h"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
using namespace superjump;
int main() {
    Delivery d;
    std::mutex sampler;
    for(unsigned hero : {1u,4u,6u}) {
        const auto tag=hero==1?"third-palm":"double-jump";
        assert(d.Begin(hero,tag,1000,5,40.f));
        assert(!d.Begin(hero,tag,1001,5,5.f));
        Delivery::Event q{};
        assert(d.Pop(q) && q.queued && q.applied==0 && q.hero==hero);
        const auto ticket=d.Ticket();
        unsigned writes=0;
        for(unsigned i=0;i<5;++i) {
            const auto now=1000+220*(i+1);
            {
                std::lock_guard sample(sampler);
                std::thread motion([&]{
                    for(unsigned collision=0;collision<3;++collision) {
                        std::unique_lock lock(sampler,std::try_to_lock);
                        assert(!lock);
                        d.Defer(ticket);
                    }
                });
                motion.join();
            }
            assert(!d.Expired(now));
            assert(d.Commit(now, true,[&](float value){assert(value==40.f); ++writes;}));
        }
        assert(writes==5 && !d.Commit(2200,true,[](float){assert(false);}));
        Delivery::Event done{};
        assert(d.Pop(done) && !done.queued && done.id==q.id && done.applied==5 &&
               done.deferred==15 && done.elapsed==1100 && !d.Pop(done));
        assert(d.Begin(hero,tag,3000,5,5.f));
        d.Defer(ticket); // an old collision must not count against the new request
        assert(d.Commit(3250,true,[](float v){assert(v==5.f);}));
        assert(!d.Expired(3500) && d.Expired(3501));
        assert(!d.Commit(3501,true,[](float){assert(false);}));
        assert(d.Pop(q) && d.Pop(done) && done.applied==1 && !done.deferred);
        assert(d.Begin(hero,tag,4000,5,40.f));
        d.Defer(d.Ticket());
        assert(!d.Commit(4050,false,[](float){assert(false);}));
        assert(d.Pop(q) && d.Pop(done) && !done.applied && done.deferred==1);
        assert(!d.Commit(4060,true,[](float){assert(false);}));
        assert(d.Begin(hero,tag,5000,5,40.f));
        d.Cancel(5010,"publication-lost");
        assert(!d.Commit(5020,true,[](float){assert(false);}));
        assert(d.Pop(q) && d.Pop(done) && !done.applied);
    }
    std::puts("Kliff, Damiane, Oongka: five writes after 15 collisions, no sixth, snapshot, owner loss, publication loss and progress timeout passed");
}
