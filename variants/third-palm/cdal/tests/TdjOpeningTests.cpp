#ifdef NDEBUG
#undef NDEBUG
#endif
#include "PalmActionBinding.h"
#include "PalmTdj110Openings.generated.h"

#include <algorithm>
#include <cstdio>
#include <vector>

using namespace superjump::palm;

struct Memory {
    static constexpr std::uintptr_t base = 0x10000;
    std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(0x60000);

    void Copy(std::uintptr_t address, const void* source, std::size_t length) {
        std::memcpy(bytes.data() + address - base, source, length);
    }

    template<class T> void Set(std::uintptr_t address, T value) {
        Copy(address, &value, sizeof(value));
    }

    static bool Read(void* context, std::uintptr_t address, void* result, std::size_t length) {
        const auto& source = static_cast<Memory*>(context)->bytes;
        if (address < base || address - base > source.size() || length > source.size() - (address - base))
            return false;
        std::memcpy(result, source.data() + address - base, length);
        return true;
    }
};

bool TestProfile(const native::Profile& profile, bool expanded = false) {
    Memory m;
    const bool lower = profile.lane == native::Lane::Lower;
    const auto rowCount = static_cast<std::uint16_t>(expanded ? (lower ? 346 : 1111) : profile.metadata_count);
    const auto nodeCount = expanded ? (lower ? 689U : 2047U) : profile.record_count;
    const auto clipCount = expanded ? (lower ? 402U : 760U) : profile.animation_count;
    constexpr std::uintptr_t slot = 0x11000, package = 0x12000, metadata = 0x13000;
    constexpr std::uintptr_t records = 0x63000, offsets = 0x68000, strings = 0x69000;
    const auto row = metadata + profile.index * 288;
    m.Set(slot, slot);
    m.Set(slot + 8, package);
    m.Set(slot + 0x10, row);
    m.Set(slot + 0x118, slot);
    m.Copy(row, profile.metadata, 288);
    using namespace superjump::current_game;
    m.Set(package + kActionMetadata, metadata);
    m.Set(package + kActionMetadataCount, rowCount);
    m.Set(package + kActionRecords, records);
    m.Set(package + kActionRecordCount, nodeCount);
    m.Set(package + 0x38, strings);
    m.Set(package + 0x40, offsets);
    m.Set(package + 0x48, clipCount);
    std::uintptr_t record = 0x6b000, header = 0x6c000;
    for (const auto& v : profile.variants) {
        m.Set(records + v.index * 8, record);
        m.Set(record + 0x10, package);
        m.Set(record + 0x28, header);
        m.Copy(header, v.bytes, v.size);
        const std::uint32_t offset = record == 0x6b000 ? 0 : 512;
        m.Set(offsets + v.clip * 4, offset);
        m.Copy(strings + offset, v.name, v.name_size);
        record += 0x40;
        header += 0x1000;
    }
    const motiontrace::Reader reader{&m, Memory::Read};
    motiontrace::Snapshot sample{};
    sample.valid = true;
    sample.hero = motiontrace::Hero::Kliff;
    sample.hero_key = 1;
    auto& captured = profile.lane == native::Lane::Lower ? sample.lower : sample.upper;
    if (!motiontrace::ReadSlot(reader, slot, captured)) return false;
    const auto accepted = binding::Classify(reader, sample, true);
    if (!accepted.valid || accepted.action != profile.action) {
        std::printf("%s profile rejected, reason=%d\n",
                    expanded ? (lower ? "Expanded lower chart" : "Expanded fist chart") : "Stock or True Double-Jump",
                    static_cast<int>(accepted.reason));
        return false;
    }
    const bool opening = profile.action == Action::InitialJump;
    if (binding::KnownOpeningSelector(captured, profile.lane, true) != opening) return false;
    captured.suppressed = true;
    if (binding::Classify(reader, sample, true).valid) return false;
    captured.suppressed = false;
    if (expanded) {
        m.Set(package + kActionMetadataCount, static_cast<std::uint16_t>(profile.index));
        if (binding::Classify(reader, sample, true).valid) return false;
        m.Set(package + kActionMetadataCount, rowCount);
        if (lower) {
            m.Set(package + kActionRecordCount, nodeCount - 1);
            if (binding::Classify(reader, sample, true).valid) return false;
            m.Set(package + kActionRecordCount, nodeCount);
            m.Set(package + 0x48, clipCount - 1);
            if (binding::Classify(reader, sample, true).valid) return false;
            m.Set(package + 0x48, clipCount);
            m.bytes[strings - Memory::base] ^= 1;
            if (binding::Classify(reader, sample, true).valid) return false;
            m.bytes[strings - Memory::base] ^= 1;
        }
    }
    m.Set(static_cast<std::uintptr_t>(0x6b010), package + 8);
    const auto badOwner = binding::Classify(reader, sample, true);
    if (badOwner.valid || badOwner.detail.record != binding::RecordFailure::Ownership) return false;
    m.Set(static_cast<std::uintptr_t>(0x6b010), package);
    m.Set(static_cast<std::uintptr_t>(0x6b028), static_cast<std::uintptr_t>(0xf0000));
    const auto unreadable = binding::Classify(reader, sample, true);
    if (unreadable.valid || unreadable.detail.record != binding::RecordFailure::Header) return false;
    m.Set(static_cast<std::uintptr_t>(0x6b028), static_cast<std::uintptr_t>(0x6c000));
    m.bytes[0x6c000 - Memory::base] ^= 1;
    const auto badContent = binding::Classify(reader, sample, true);
    return !badContent.valid && badContent.detail.record == binding::RecordFailure::Content;
}

int main() {
    for (const auto& profile : native::tdj110::kProfiles)
        if (!TestProfile(profile) || !TestProfile(profile, true)) return 1;
    for (const auto& profile : native::verified_records::kProfiles)
        if (profile.lane == native::Lane::Lower && (!TestProfile(profile) || !TestProfile(profile, true))) return 1;
    for (const auto& profile : native::verified_records::kProfiles)
        if (profile.action != Action::InitialJump && !TestProfile(profile, true)) return 1;
    std::puts("Stock and True Double-Jump openings verified on normal and expanded lower charts. Expanded palm records verified.");
    return 0;
}
