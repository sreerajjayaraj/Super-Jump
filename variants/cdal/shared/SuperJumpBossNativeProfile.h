#pragma once
#include "SuperJumpBossGuard.h"
namespace superjump::boss {
inline Profile ValidateProfile(const Reader& reader,uintptr_t base) {
    if(!current_game::VerifyBoss(reader,base)) return {};
    Profile current{base,base+current_game::kUiRoot,base+current_game::kCharacterInfo,
                    base+current_game::kClientUserActorVtable,true,base+current_game::kActorRoot};
    current.general_vtables={base+current_game::kClientNormalInGameActorVtable,
        base+current_game::kClientChildOnlyInGameActorVtable,base+current_game::kClientActorVtable};
    current.extra_player_vtable=base+current_game::kCommonActorVtable;
    current.verified_control_roster=true;
    current.current_layout=true;
    return current;
}
}
