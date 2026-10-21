#pragma once
#include "Protocol.h"
#include <z64.h>
#include <algorithm>
#include <cstring>

namespace sohcraft {
inline proto::InventoryState ZeldaInventory(const SaveContext& save,unsigned session,unsigned dungeon) {
    proto::InventoryState out{};out.flags=1;out.session=session;out.selectedItem=ITEM_NONE;
    out.age=save.linkAge;out.dungeon=dungeon;out.equipment=save.inventory.equipment|(unsigned(save.equips.equipment)<<16);
    out.upgrades=save.inventory.upgrades;out.questItems=save.inventory.questItems;
    out.rupees=std::max(0,int(save.rupees));out.magic=std::max(0,int(save.magic));
    std::memcpy(out.slots,save.inventory.items,24);
    std::memcpy(out.buttonItems,save.equips.buttonItems,4);
    std::memcpy(out.cButtonSlots,save.equips.cButtonSlots,3);
    for(unsigned i=0;i<16;++i)out.ammo[i]=std::max(0,int(save.inventory.ammo[i]));
    std::memcpy(out.dungeonItems,save.inventory.dungeonItems,20);
    std::memcpy(out.dungeonKeys,save.inventory.dungeonKeys,19);out.dungeonKeys[19]=-1;
    auto add=[&](unsigned item,unsigned count=1){if(item<proto::kItemCount)out.counts[item]+=count;};
    for(unsigned i=0;i<24;++i) {
        unsigned id=save.inventory.items[i];unsigned count=1;
        if(i==SLOT_STICK||i==SLOT_NUT||i==SLOT_BOMB||i==SLOT_BOMBCHU||i==SLOT_BEAN)count=out.ammo[i];
        add(id,count);
    }
    for(int group=0;group<4;++group)for(int i=0;i<3;++i)
        if(save.inventory.equipment&(1u<<(group*4+i)))add(ITEM_SWORD_KOKIRI+group*3+i);
    if(save.inventory.equipment&(1u<<3)){out.counts[ITEM_SWORD_BGS]=0;add(ITEM_SWORD_BROKEN);}
    else if(out.counts[ITEM_SWORD_BGS]&&!save.bgsFlag){out.counts[ITEM_SWORD_BGS]=0;add(ITEM_SWORD_KNIFE);}
    const int bases[]={ITEM_QUIVER_30,ITEM_BOMB_BAG_20,ITEM_BRACELET,ITEM_SCALE_SILVER,ITEM_WALLET_ADULT,ITEM_BULLET_BAG_30,ITEM_STICK_UPGRADE_20,ITEM_NUT_UPGRADE_30};
    const int shifts[]={0,3,6,9,12,14,17,20};
    const int masks[]={7,7,7,7,3,7,7,7};
    for(int i=0;i<8;++i){unsigned value=(save.inventory.upgrades>>shifts[i])&masks[i];
        if(i>=6){if(value>=2)add(bases[i]+std::min(value,3u)-2);}else if(value)add(bases[i]+std::min(value,i==3||i==4?2u:3u)-1);}
    for(int i=0;i<6;++i)if(save.inventory.questItems&(1u<<i))add(ITEM_MEDALLION_FOREST+i);
    for(int i=0;i<12;++i)if(save.inventory.questItems&(1u<<(i+6)))add(ITEM_SONG_MINUET+i);
    for(int i=0;i<5;++i)if(save.inventory.questItems&(1u<<(i+18)))add(ITEM_KOKIRI_EMERALD+i);
    add(ITEM_SKULL_TOKEN,std::max(0,int(save.inventory.gsTokens)));
    add(ITEM_HEART_PIECE,(save.inventory.questItems>>28)&15);
    add(ITEM_HEART_CONTAINER,std::max(0,int(save.healthCapacity)/16-3));
    add(ITEM_RUPEE_GREEN,out.rupees);
    if(save.isMagicAcquired)add(save.isDoubleMagicAcquired?ITEM_DOUBLE_MAGIC:ITEM_SINGLE_MAGIC);
    if(save.isDoubleDefenseAcquired)add(ITEM_DOUBLE_DEFENSE);
    if(dungeon<20){for(int i=0;i<3;++i)if(save.inventory.dungeonItems[dungeon]&(1u<<i))add(ITEM_KEY_BOSS+i);
        if(dungeon<19)add(ITEM_KEY_SMALL,std::max(0,int(save.inventory.dungeonKeys[dungeon])));}
    if(save.inventory.items[SLOT_BOW]!=ITEM_NONE)add(ITEM_ARROWS_SMALL,out.ammo[SLOT_BOW]);
    if(save.inventory.items[SLOT_SLINGSHOT]!=ITEM_NONE)add(ITEM_SEEDS,out.ammo[SLOT_SLINGSHOT]);
    return out;
}
inline int ZeldaUsableItem(unsigned id) {
    if(id==ITEM_SWORD_KNIFE)return ITEM_SWORD_BGS;
    if(id==ITEM_ARROW_FIRE)return ITEM_BOW_ARROW_FIRE;
    if(id==ITEM_ARROW_ICE)return ITEM_BOW_ARROW_ICE;
    if(id==ITEM_ARROW_LIGHT)return ITEM_BOW_ARROW_LIGHT;
    return id;
}
inline bool ZeldaItemOwned(const proto::InventoryState& inventory,unsigned id) {
    if(id>=proto::kItemCount)return false;
    // Ownership survives spending the last round while its native actor is held.
    if(id==ITEM_BOMB || id==ITEM_BOMBCHU)
        return std::find(std::begin(inventory.slots),std::end(inventory.slots),id)!=std::end(inventory.slots);
    if(id>=ITEM_BOW_ARROW_FIRE&&id<=ITEM_BOW_ARROW_LIGHT){unsigned arrows[]={ITEM_ARROW_FIRE,ITEM_ARROW_ICE,ITEM_ARROW_LIGHT};return inventory.counts[ITEM_BOW]&&inventory.counts[arrows[id-ITEM_BOW_ARROW_FIRE]];}
    return inventory.counts[id]!=0;
}
}
