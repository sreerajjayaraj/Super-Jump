// Included inside superjump::boss after the native registry reader.
struct ControlRoster {
    uintptr_t entries=0;
    uint32_t count=0,capacity=0;
};

inline bool ReadControlRoster(const Reader& r,uintptr_t context,ControlRoster& roster) {
    static_assert(offsetof(ControlRoster,count)==8 && offsetof(ControlRoster,capacity)==12);
    // The roster supplies candidates only. Validate each against the live registry.
    return r.Get(context+current_game::kRosterArray,roster) && roster.count<=roster.capacity &&
        roster.count<=8192 && (!roster.count || roster.entries>=0x10000);
}

inline bool ReadPlayableActor(const Reader& r,const Profile& p,uintptr_t actor) {
    uintptr_t table=0,parts=0,status=0;
    uint16_t index=0;
    uint32_t key=0;
    InfoEntry info{};
    return r.Get(actor,table) && KnownPrimary(p,table) &&
        r.Get(actor+current_game::kActorParts,parts) && r.Get(parts+current_game::kPartsStatus,status) &&
        r.Get(status+current_game::kCharacterRow,index) && ReadInfoEntry(r,p,index,info) &&
        r.Get(info.info+(p.current_layout?current_game::kCharacterKey:8),key) && (key==1 || key==4 || key==6);
}

inline bool HasLocalControl(const Reader& r,uintptr_t actor,uintptr_t token) {
    uintptr_t actorToken=0;
    uint8_t local=0;
    return r.Get(actor+0x94,local) && local &&
        r.Get(actor+0xA0,actorToken) && actorToken==token;
}

// The native scheduler's work list empties between frames. Retain its last
// canonical actor as a discovery hint shared by the worker and frame reader.
inline std::atomic<uintptr_t> g_activeActorHint{0};

inline uintptr_t ReadActiveActor(const Reader& r,const Profile& p,uintptr_t context) {
    uintptr_t active=0,defaultActor=0;
    if (!p.verified_control_roster) return 0;
    uintptr_t token=0,registry=0;
    Registry map{};
    if (!r.Get(context+current_game::kManagerUser,token) || !token || !r.Get(context+8,registry) ||
        !LoadRegistry(r,registry,map) || !r.Get(context+current_game::kManagerDefault,defaultActor)) return 0;

    uint32_t activeUid=0;
    const auto consider=[&](uintptr_t actor) {
        if (!actor || actor==active || !HasLocalControl(r,actor,token)) return true;
        uintptr_t registered=0;
        uint32_t uid=0;
        if (!r.Get(actor+0x60,uid) || FindActor(r,map,uid,registered)!=Lookup::Found ||
            registered!=actor || !ReadPlayableActor(r,p,actor)) return true;
        if (active && active!=actor) return false;
        active=actor;
        activeUid=uid;
        return true;
    };
    // ID 194 is borrowed. A typed user slot is another candidate, never
    // authority by itself. The local token, UID and registration must agree.
    uintptr_t managerType=0,userType=0,controlled=0;
    const bool typed=r.Get(context,managerType) && managerType==p.base+current_game::kManager &&
                     r.Get(token,userType) && userType==p.player_vtable;
    if (typed && (!r.Get(token+current_game::kUserControlled,controlled) || !consider(controlled))) return 0;
    if (!consider(defaultActor) || !consider(g_activeActorHint.load(std::memory_order_acquire))) return 0;
    ControlRoster roster{};
    if (ReadControlRoster(r,context,roster)) {
        for (uint32_t i=0;i<roster.count;++i) {
            uintptr_t actor=0;
            if (r.Get(roster.entries+8ULL*i,actor) && !consider(actor)) return 0;
        }
    }
    uintptr_t liveToken=0,liveRegistry=0,registered=0;
    Registry after{};
    if (!active || !r.Get(context+current_game::kManagerUser,liveToken) || liveToken!=token ||
        !r.Get(context+8,liveRegistry) || liveRegistry!=registry ||
        !LoadRegistry(r,liveRegistry,after) || FindActor(r,after,activeUid,registered)!=Lookup::Found ||
        registered!=active || !HasLocalControl(r,active,token)) return 0;
    uintptr_t check=0;
    if (typed && (!r.Get(context,check) || check!=managerType || !r.Get(token,check) || check!=userType ||
                  !r.Get(token+current_game::kUserControlled,check) || check!=controlled)) return 0;
    g_activeActorHint.store(active,std::memory_order_release);
    return active;
}

inline bool MatchesActiveActor(const Reader& r,const Profile& p,uintptr_t root,
                               uintptr_t context,uintptr_t actor) {
    uintptr_t current=0,liveContext=0;
    return actor && r.Get(p.actor_root_slot,current) && current==root &&
        r.Get(root+superjump::current_game::kWorldManager,liveContext) && liveContext==context &&
        ReadActiveActor(r,p,context)==actor;
}
