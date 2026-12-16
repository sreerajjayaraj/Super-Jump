#pragma once
#include "CurrentGameplayLayout.h"

namespace superjump::port {
// CDAL supplies every site and field. An offset is never a module address.
// Check the catalog entry against the published symbol before binding it.
struct PublicSite {
    uint32_t id;
    const char* name;
    cdal_kind kind;
    uintptr_t& target;
    bool Resolve(uintptr_t base,std::string& why) const {
        cdal_entry_info info{};
        info.struct_size=sizeof(info);
        if (cdal_lookup(id,&info)!=CDAL_OK || info.id!=id || !info.name ||
            std::strcmp(info.name,name)!=0 || !info.ok || !info.value ||
            (info.status!=CDAL_STATUS_RESOLVED && info.status!=CDAL_STATUS_VERIFIED)) {
            why=std::string("Public CDAL ID unavailable: ")+name;
            return false;
        }
        if (info.kind!=kind) {
            why=std::string("Public CDAL kind mismatch: ")+name;
            return false;
        }
        if (kind==CDAL_KIND_OFFSET) {
            if (info.address || info.value>0xffff) {
                why=std::string("Invalid public field: ")+name;
                return false;
            }
            target=static_cast<uintptr_t>(info.value);
            return true;
        }
        if (info.address<=base || info.value!=info.address-base ||
            !current_game::Bind(target,base,info.address,kind==CDAL_KIND_FUNCTION || kind==CDAL_KIND_CODE)) {
            why=std::string("Invalid public image site: ")+name;
            return false;
        }
        return true;
    }
};
}
