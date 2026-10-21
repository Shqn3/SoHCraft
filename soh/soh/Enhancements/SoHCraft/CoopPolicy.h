#pragma once
#include <string_view>
#include <cstdint>
namespace sohcraft {
inline bool CoopLinkVisible(bool steve,std::uint32_t world,std::uint32_t current,std::uint64_t received,std::uint64_t now) {
    return !steve&&world==current&&received&&now-received<=3000;
}
inline bool ValidCoopKey(std::string_view key) {
    if(key.size()!=36)return false;
    for(unsigned i=0;i<36;++i) {
        bool dash=i==8||i==13||i==18||i==23;
        if(dash?key[i]!='-':!((key[i]>='0'&&key[i]<='9')||(key[i]>='a'&&key[i]<='f')))return false;
    }
    return true;
}
// Membership and poses remain live while progress waits for a local sequence.
inline bool CoopProgressPacket(std::string_view type) {
    return type=="UPDATE_TEAM_STATE"||type=="SET_FLAG"||type=="UNSET_FLAG"||type=="GIVE_ITEM"
        ||type=="UPDATE_DUNGEON_ITEMS"||type=="UPDATE_BEANS_COUNT"||type=="SET_CHECK_STATUS"||type=="ENTRANCE_DISCOVERED";
}
inline bool AnchorSharedType(std::string_view type) {
    return type=="UPDATE_CLIENT_STATE"||type=="ALL_CLIENT_STATE"||type=="REQUEST_TEAM_STATE"||type=="UPDATE_TEAM_STATE"
        ||type=="SET_FLAG"||type=="UNSET_FLAG"||type=="GIVE_ITEM"||type=="UPDATE_DUNGEON_ITEMS"
        ||type=="UPDATE_BEANS_COUNT"||type=="GAME_COMPLETE"||type=="SET_CHECK_STATUS"||type=="ENTRANCE_DISCOVERED"
        ||type=="PLAYER_UPDATE";
}
}
