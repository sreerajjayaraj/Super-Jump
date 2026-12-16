#pragma once
#include "CurrentGameplayLayout.generated.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace superjump::current_game {
template<class Reader, size_t N>
inline bool MatchBlocks(const Reader& reader, uintptr_t base,
                        const Block (&blocks)[N], bool allowInstantAxiom = false) {
    if (!base) return false;
    std::array<uint8_t,256> bytes{};
    for (const auto& block : blocks) {
        for (size_t offset=0; offset<block.size;) {
            const auto length=(std::min)(bytes.size(),block.size-offset);
            const uintptr_t code=block.rva+offset;
            if (!reader.Bytes(base+code,bytes.data(),length)) return false;
            if (allowInstantAxiom && code<=kAxiomDelay && length>=6 && kAxiomDelay-code<=length-6) {
                const auto pos=kAxiomDelay-code;
                if (std::all_of(bytes.begin()+pos,bytes.begin()+pos+6,
                                [](uint8_t value){return value==0x90;}))
                    memcpy(bytes.data()+pos,block.bytes+offset+pos,6);
            }
            if (memcmp(bytes.data(),block.bytes+offset,length)) return false;
            offset+=length;
        }
    }
    return true;
}

template<class Reader, size_t N>
inline bool MatchPointers(const Reader& reader, uintptr_t base, const Pointer (&bindings)[N]) {
    for (const auto& binding : bindings) {
        uintptr_t pointer=0;
        if (!reader.Get(base+binding.slot,pointer) || pointer!=base+binding.target) return false;
    }
    return true;
}

template<class Reader>
inline bool VerifyBoss(const Reader& reader, uintptr_t base) {
    return MatchBlocks(reader,base,kBossBlocks) && MatchPointers(reader,base,kBossPointers);
}

template<class Reader>
inline bool VerifyTraversal(const Reader& reader, uintptr_t base) {
    return MatchBlocks(reader,base,kTraversalBlocks,true) && MatchPointers(reader,base,kTraversalPointers);
}
} // namespace superjump::current_game
