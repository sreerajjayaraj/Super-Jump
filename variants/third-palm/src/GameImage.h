#pragma once

#include "SiteResolver.h"
#include <Windows.h>
#include <array>
#include <vector>

namespace superjump {

bool ReadGameMemory(void*, std::uintptr_t address, void* output, std::size_t size) noexcept;
bool GameRegion(std::uintptr_t base, std::uintptr_t address, std::size_t size, bool executable) noexcept;

struct Witness {
    std::uintptr_t address{};
    std::array<std::uint8_t, 64> bytes{};
    std::size_t length{};
    bool Matches() const noexcept;
};

struct LoadedSites {
    NativeSites sites;
    std::array<Witness, 2> original;
    std::array<Witness, 5> dependencies;
    std::array<Witness, 4> jumpCommitDependencies;
    bool DependenciesMatch() const noexcept;
};

enum class ImageReadFault { None, InvalidLayout, ForeignRegion, QueryUnavailable,
                            ProtectionUnavailable, ReadUnavailable };

struct ImageReadFailure {
    const char* stage{"none"};
    ImageReadFault fault{};

    bool Retryable() const noexcept {
        return fault == ImageReadFault::QueryUnavailable || fault == ImageReadFault::ProtectionUnavailable ||
               fault == ImageReadFault::ReadUnavailable;
    }
};

inline constexpr unsigned kImageSnapshotAttempts = 5;

struct GameResolution {
    ResolveError error{ResolveError::InvalidImage};
    LoadedSites live;
    ImageReadFailure imageFailure;
    ImageReadFailure firstImageFailure;
    unsigned attempts{1};
};

GameResolution ResolveGameImage(HMODULE module);

} // namespace superjump
