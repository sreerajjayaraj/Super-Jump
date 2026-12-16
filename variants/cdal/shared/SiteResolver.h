#pragma once
#include <cstdint>
#include <array>
namespace superjump {
struct NativeSites {
    uint32_t motion{};
    std::array<uint32_t,2> palm{},palmReturnSites{};
    bool HasJumpCommit() const { return false; } // No standalone commit observer in this preview.
};
}
