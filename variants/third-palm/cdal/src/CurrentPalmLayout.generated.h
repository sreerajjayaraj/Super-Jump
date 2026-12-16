#pragma once
#include "CurrentGameplayLayout.h"

namespace superjump::current_game {
inline constexpr uintptr_t kJumpBlocked = 0x3F9;
inline constexpr uintptr_t kLaunchVelocityY = 0x3A4;
inline constexpr uintptr_t kActionMetadata = 0x1F0;
inline constexpr uintptr_t kActionMetadataCount = 0x268;
inline constexpr uintptr_t kActionRecords = 0x200;
inline constexpr uintptr_t kActionRecordCount = 0x208;
}
