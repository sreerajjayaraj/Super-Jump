#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cmath>

namespace superjump {
// The runtime mutex serializes requests, committed writes and event extraction.
// Only Ticket and Defer can run concurrently. No waiting or logging on a callback.
class Delivery {
public:
    struct Event {
        unsigned id{}, hero{}, requested{}, applied{}, deferred{};
        std::uint64_t elapsed{};
        float strength{};
        const char* trigger{};
        const char* reason{};
        bool queued{};
    };
    bool Begin(unsigned hero,const char* trigger,std::uint64_t now,unsigned count,float strength) noexcept {
        if (current_.id || used_+2>events_.size() || !count ||
            !std::isfinite(strength) || strength<0.1f || strength>120.f) return false;
        if (!++serial_) ++serial_;
        current_={serial_,hero,count,0,0,0,strength,trigger,"queued",true};
        start_=progress_=now;
        Push();
        ticket_.store(std::uint64_t{serial_}<<32,std::memory_order_release);
        return true;
    }
    unsigned Ticket() const noexcept {
        return static_cast<unsigned>(ticket_.load(std::memory_order_acquire)>>32);
    }
    void Defer(unsigned id) noexcept {
        if (!id) return;
        auto old=ticket_.load(std::memory_order_acquire);
        if ((old>>32)==id && static_cast<unsigned>(old)!=UINT32_MAX)
            ticket_.compare_exchange_strong(old,old+1,std::memory_order_relaxed);
    }
    bool Expired(std::uint64_t now) const noexcept {
        return current_.id && (now<progress_ || now-progress_>250);
    }
    template<class Write>
    bool Commit(std::uint64_t now,bool validated,Write write) noexcept {
        if (!current_.id) return false;
        if (!validated || Expired(now)) {
            Cancel(now,validated?"progress-timeout":"invalidated"); return false;
        }
        write(current_.strength);
        progress_=now;
        if (++current_.applied==current_.requested) Cancel(now,"complete");
        return true;
    }
    void Cancel(std::uint64_t now,const char* reason) noexcept {
        if (!current_.id) return;
        current_.deferred=static_cast<unsigned>(ticket_.exchange(0,std::memory_order_acq_rel));
        current_.elapsed=now>=start_?now-start_:0;
        current_.reason=reason;
        current_.queued=false;
        Push();
        current_={};
    }
    bool Pop(Event& event) noexcept {
        if (!used_) return false;
        event=events_[head_];
        head_=(head_+1)%events_.size();
        --used_;
        return true;
    }
private:
    void Push() noexcept {
        events_[(head_+used_)%events_.size()]=current_;
        ++used_;
    }
    Event current_{};
    unsigned serial_{};
    std::uint64_t start_{},progress_{};
    std::atomic<std::uint64_t> ticket_{};
    std::array<Event,16> events_{};
    std::size_t head_{},used_{};
};
}
