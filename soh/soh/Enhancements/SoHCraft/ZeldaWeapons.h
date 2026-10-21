#pragma once
#include "ZeldaInventory.h"
namespace sohcraft {
inline bool NativeProjectileTool(unsigned id) {
    return id==ITEM_HOOKSHOT||id==ITEM_LONGSHOT||id==ITEM_BOOMERANG;
}
inline bool ClickFiredTool(unsigned id) { return NativeProjectileTool(id); }
inline bool MinecraftWeapon(unsigned id) {
    return id==ITEM_STICK||id==ITEM_HAMMER||id==ITEM_BOW||id==ITEM_SLINGSHOT||id==ITEM_ARROW_FIRE||id==ITEM_ARROW_ICE||id==ITEM_ARROW_LIGHT
        || id>=ITEM_BOW_ARROW_FIRE&&id<=ITEM_BOW_ARROW_LIGHT||id>=ITEM_SWORD_KOKIRI&&id<=ITEM_SHIELD_MIRROR||id==ITEM_SWORD_KNIFE;
}
// Match Player's original normal/jumpslash damage categories. Minecraft damage
// and its 1.5x critical multiplier must not replace an enemy's Zelda table.
inline unsigned ZeldaDamageFlag(unsigned id,bool jump=false) {
    switch(id) {
        case ITEM_STICK:return jump?DMG_JUMP_MASTER:DMG_DEKU_STICK;
        case ITEM_HAMMER:return jump?DMG_HAMMER_JUMP:DMG_HAMMER_SWING;
        case ITEM_SLINGSHOT:return DMG_SLINGSHOT;
        case ITEM_HOOKSHOT:case ITEM_LONGSHOT:return DMG_HOOKSHOT;
        case ITEM_BOOMERANG:return DMG_BOOMERANG;
        case ITEM_SWORD_KOKIRI:case ITEM_SWORD_KNIFE:return jump?DMG_JUMP_KOKIRI:DMG_SLASH_KOKIRI;
        case ITEM_SWORD_MASTER:return jump?DMG_JUMP_MASTER:DMG_SLASH_MASTER;
        case ITEM_SWORD_BGS:return jump?DMG_JUMP_GIANT:DMG_SLASH_GIANT;
        case ITEM_ARROW_FIRE:case ITEM_BOW_ARROW_FIRE:return DMG_ARROW_FIRE;
        case ITEM_ARROW_ICE:case ITEM_BOW_ARROW_ICE:return DMG_ARROW_ICE;
        case ITEM_ARROW_LIGHT:case ITEM_BOW_ARROW_LIGHT:return DMG_ARROW_LIGHT;
        default:return DMG_ARROW_NORMAL;
    }
}
inline bool ConsumeZeldaShot(SaveContext& save,unsigned id) {
    auto state=ZeldaInventory(save,0,0);if(!ZeldaItemOwned(state,id))return false;
    bool seed=id==ITEM_SLINGSHOT;
    if(!seed&&id!=ITEM_BOW&&id!=ITEM_ARROW_FIRE&&id!=ITEM_ARROW_ICE&&id!=ITEM_ARROW_LIGHT&&!(id>=ITEM_BOW_ARROW_FIRE&&id<=ITEM_BOW_ARROW_LIGHT))return false;
    unsigned slot=seed?SLOT_SLINGSHOT:SLOT_BOW;
    unsigned magic=id==ITEM_ARROW_FIRE||id==ITEM_BOW_ARROW_FIRE||id==ITEM_ARROW_ICE||id==ITEM_BOW_ARROW_ICE?4:
        id==ITEM_ARROW_LIGHT||id==ITEM_BOW_ARROW_LIGHT?8:0;
    if(save.inventory.ammo[slot]<=0||save.magic<magic)return false;
    --save.inventory.ammo[slot];save.magic-=magic;return true;
}
}
