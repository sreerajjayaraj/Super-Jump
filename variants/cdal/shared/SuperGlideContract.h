#pragma once

#include <PalmMenuModeContract.h>
#include <limits>

namespace superjump::super_glide {

// SuperGlide's movement wrapper saves the frame, calls its powered-movement
// callback and tail-jumps through the forwarding slot. These instruction
// witnesses bind that slot and the powered flag to the actual implementation.
// They are never used to call SuperGlide or to modify its state.
inline constexpr uintptr_t kWrapperRva = 0x6b5cc;
inline constexpr uintptr_t kForwardSlot = 0x15c960;
inline constexpr uintptr_t kFlightSlot = 0x15c978;
inline constexpr uintptr_t kPoweredFlag = 0xd8;
inline constexpr uintptr_t kFlightReadRva = 0x764e;
inline constexpr uintptr_t kAdvanceRva = 0x7dcb;
inline constexpr uintptr_t kActivateRva = 0x47329;
inline constexpr uintptr_t kDeactivateRva = 0x46fc0;
inline constexpr uintptr_t kPublishStateRva = 0x17130;

inline constexpr std::array<uint8_t, 344> kWrapper{
    0x9c, 0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, 0x41, 0x50, 0x41, 0x51,
    0x41, 0x52, 0x41, 0x53, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
    0x48, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00, 0xf3, 0x0f, 0x7f, 0x04, 0x24,
    0xf3, 0x0f, 0x7f, 0x4c, 0x24, 0x10, 0xf3, 0x0f, 0x7f, 0x54, 0x24, 0x20,
    0xf3, 0x0f, 0x7f, 0x5c, 0x24, 0x30, 0xf3, 0x0f, 0x7f, 0x64, 0x24, 0x40,
    0xf3, 0x0f, 0x7f, 0x6c, 0x24, 0x50, 0xf3, 0x0f, 0x7f, 0x74, 0x24, 0x60,
    0xf3, 0x0f, 0x7f, 0x7c, 0x24, 0x70, 0xf3, 0x44, 0x0f, 0x7f, 0x84, 0x24,
    0x80, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x7f, 0x8c, 0x24, 0x90, 0x00,
    0x00, 0x00, 0xf3, 0x44, 0x0f, 0x7f, 0x94, 0x24, 0xa0, 0x00, 0x00, 0x00,
    0xf3, 0x44, 0x0f, 0x7f, 0x9c, 0x24, 0xb0, 0x00, 0x00, 0x00, 0xf3, 0x44,
    0x0f, 0x7f, 0xa4, 0x24, 0xc0, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x7f,
    0xac, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x7f, 0xb4, 0x24,
    0xe0, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x7f, 0xbc, 0x24, 0xf0, 0x00,
    0x00, 0x00, 0x49, 0x89, 0xe4, 0x4c, 0x89, 0xe1, 0x48, 0x83, 0xe4, 0xf0,
    0x48, 0x83, 0xec, 0x20, 0xe8, 0x93, 0xa9, 0xf9, 0xff, 0x4c, 0x89, 0xe4,
    0xf3, 0x0f, 0x6f, 0x04, 0x24, 0xf3, 0x0f, 0x6f, 0x4c, 0x24, 0x10, 0xf3,
    0x0f, 0x6f, 0x54, 0x24, 0x20, 0xf3, 0x0f, 0x6f, 0x5c, 0x24, 0x30, 0xf3,
    0x0f, 0x6f, 0x64, 0x24, 0x40, 0xf3, 0x0f, 0x6f, 0x6c, 0x24, 0x50, 0xf3,
    0x0f, 0x6f, 0x74, 0x24, 0x60, 0xf3, 0x0f, 0x6f, 0x7c, 0x24, 0x70, 0xf3,
    0x44, 0x0f, 0x6f, 0x84, 0x24, 0x80, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f,
    0x6f, 0x8c, 0x24, 0x90, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x6f, 0x94,
    0x24, 0xa0, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x6f, 0x9c, 0x24, 0xb0,
    0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f, 0x6f, 0xa4, 0x24, 0xc0, 0x00, 0x00,
    0x00, 0xf3, 0x44, 0x0f, 0x6f, 0xac, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xf3,
    0x44, 0x0f, 0x6f, 0xb4, 0x24, 0xe0, 0x00, 0x00, 0x00, 0xf3, 0x44, 0x0f,
    0x6f, 0xbc, 0x24, 0xf0, 0x00, 0x00, 0x00, 0x48, 0x81, 0xc4, 0x00, 0x01,
    0x00, 0x00, 0x41, 0x5f, 0x41, 0x5e, 0x41, 0x5d, 0x41, 0x5c, 0x41, 0x5b,
    0x41, 0x5a, 0x41, 0x59, 0x41, 0x58, 0x5f, 0x5e, 0x5d, 0x5b, 0x5a, 0x59,
    0x58, 0x9d, 0xff, 0x25, 0x3c, 0x12, 0x0f, 0x00,
};

inline constexpr std::array<uint8_t, 16> kFlightRead{
    0x48, 0x8b, 0x05, 0x23, 0x53, 0x15, 0x00, 0x80, 0xb8, 0xd8, 0x00, 0x00,
    0x00, 0x00, 0x74, 0x65,
};

inline constexpr std::array<uint8_t, 13> kAdvance{
    0x48, 0x8b, 0x94, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xe8, 0x88, 0xee, 0x03,
    0x00,
};

inline constexpr std::array<uint8_t, 17> kActivate{
    0xc6, 0x87, 0xd8, 0x00, 0x00, 0x00, 0x01, 0xc7, 0x87, 0xe0, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x00,
};

inline constexpr std::array<uint8_t, 20> kDeactivate{
    0xc7, 0x81, 0xd8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc7, 0x81,
    0xe0, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00,
};

inline constexpr std::array<uint8_t, 14> kPublishState{
    0x48, 0x8b, 0x0d, 0x41, 0x58, 0x14, 0x00, 0x48, 0x89, 0x35, 0x3a, 0x58,
    0x14, 0x00,
};

enum class Region { Code, ImageSlot, Relay, State };
using CheckRegion = bool (*)(Region, uintptr_t, uintptr_t, size_t);

inline bool WindowsRegion(Region kind, uintptr_t module, uintptr_t at, size_t size) {
    switch (kind) {
    case Region::Code:
        return native_memory::Region(at,size,module,MEM_IMAGE,PAGE_EXECUTE_READ);
    case Region::ImageSlot:
        return menu60::WritableSlot(module,at,size);
    case Region::Relay:
        return menu60::PrivateExecutable(nullptr,at,size);
    case Region::State: {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(at),&info,sizeof(info))!=sizeof(info))
            return false;
        return native_memory::Region(at,size,reinterpret_cast<uintptr_t>(info.AllocationBase),
                                     MEM_PRIVATE,PAGE_READWRITE);
    }
    }
    return false;
}

inline bool Address(uintptr_t at, size_t size) {
    return at>=0x10000 && at<0x800000000000ULL-size;
}

using Entry = std::array<uint8_t, menu60::kStepperPrefix.size()>;
using AbsoluteJump = std::array<uint8_t,menu60::kAbsoluteSpan>;

struct Snapshot {
    Entry entry{};
    Entry underlying{};
    uintptr_t relay{};
    uintptr_t original{};
    uintptr_t state{};
    bool operator==(const Snapshot&) const = default;
};

struct View {
    boss::Reader inner;
    uintptr_t stepper;
    uintptr_t module;
    CheckRegion region = WindowsRegion;
    Snapshot proof{};
    bool verified{};

    template<class T>
    bool Code(uintptr_t rva, const T& expected) const {
        T read{};
        return region(Region::Code,module,module+rva,sizeof(T)) &&
               inner.Get(module+rva,read) && read==expected;
    }
    bool Slot(uintptr_t rva, uintptr_t& value) const {
        return region(Region::ImageSlot,module,module+rva,sizeof(value)) &&
               inner.Get(module+rva,value);
    }
    bool AbsoluteTarget(uintptr_t at, uintptr_t& target) const {
        AbsoluteJump bytes{};
        if (!Address(at,bytes.size()) || !region(Region::Relay,module,at,bytes.size()) ||
            !inner.Get(at,bytes) || std::memcmp(bytes.data(),menu60::kAbsoluteJump.data(),
                                                 menu60::kAbsoluteJump.size())) return false;
        std::memcpy(&target,bytes.data()+menu60::kAbsoluteJump.size(),sizeof(target));
        return Address(target,1);
    }
    bool Idle(uintptr_t& state) const {
        uint8_t active{};
        return Slot(kFlightSlot,state) && Address(state,kPoweredFlag+sizeof(active)) &&
               region(Region::State,module,state+kPoweredFlag,sizeof(active)) &&
               inner.Get(state+kPoweredFlag,active) && active==0;
    }
    bool StillIdle() const {
        if (!module) return true;
        uintptr_t first{},second{};
        return Idle(first) && Idle(second) && first==second;
    }
    bool Observe(Snapshot& sample, bool forBoost) const {
        if (!inner.Get(stepper,sample.entry) || sample.entry[0]!=0xe9 ||
            !std::equal(sample.entry.begin()+menu60::kRelJump,sample.entry.end(),
                        menu60::kStepperPrefix.begin()+menu60::kRelJump)) return false;
        int32_t displacement{};
        std::memcpy(&displacement,sample.entry.data()+1,sizeof(displacement));
        sample.relay=static_cast<uintptr_t>(static_cast<int64_t>(stepper+menu60::kRelJump)+displacement);
        uintptr_t handler{};
        if (!AbsoluteTarget(sample.relay,handler) || handler!=module+kWrapperRva ||
            !Slot(kForwardSlot,sample.original) || sample.original==sample.relay ||
            sample.original==stepper) return false;

        uintptr_t previous{};
        if (AbsoluteTarget(sample.original,previous)) {
            if (previous==sample.original || previous==sample.relay || previous==handler || previous==stepper)
                return false;
            const auto relative=static_cast<int64_t>(previous)-static_cast<int64_t>(stepper+menu60::kRelJump);
            if (relative<std::numeric_limits<int32_t>::min() || relative>std::numeric_limits<int32_t>::max())
                return false;
            sample.underlying=sample.entry;
            const auto former=static_cast<int32_t>(relative);
            std::memcpy(sample.underlying.data()+1,&former,sizeof(former));
        } else {
            // A standalone MinHook trampoline replays the two displaced
            // instructions, then jumps directly back into the same function.
            const auto length=menu60::kStepperPrefix.size()+menu60::kAbsoluteSpan;
            if (!Address(sample.original,length) || !region(Region::Relay,module,sample.original,length) ||
                !inner.Get(sample.original,sample.underlying) || sample.underlying!=menu60::kStepperPrefix ||
                !AbsoluteTarget(sample.original+menu60::kStepperPrefix.size(),previous) ||
                previous!=stepper+menu60::kStepperPrefix.size()) return false;
        }
        return !forBoost || Idle(sample.state);
    }
    bool Prepare(bool forBoost) {
        verified=false;
        if (!Address(module,kFlightSlot+sizeof(uintptr_t)) ||
            !Code(kWrapperRva,kWrapper) || !Code(kFlightReadRva,kFlightRead) ||
            !Code(kAdvanceRva,kAdvance) || !Code(kActivateRva,kActivate) ||
            !Code(kDeactivateRva,kDeactivate) || !Code(kPublishStateRva,kPublishState)) return false;
        Snapshot first{},second{};
        if (!Observe(first,forBoost) || !Observe(second,forBoost) || first!=second) return false;
        proof=first;
        return verified=true;
    }
    static bool Read(void* context, uintptr_t at, void* output, size_t size) {
        const auto& view=*static_cast<const View*>(context);
        if (!view.inner.Bytes(at,output,size)) return false;
        if (view.verified && at==view.stepper && size>=view.proof.entry.size()) {
            if (std::memcmp(output,view.proof.entry.data(),view.proof.entry.size())) return false;
            std::memcpy(output,view.proof.underlying.data(),view.proof.underlying.size());
        }
        return true;
    }
    boss::Reader Reader() { return {this, Read}; }
};

} // namespace superjump::super_glide
