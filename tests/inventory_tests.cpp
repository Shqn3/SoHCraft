#include "ZeldaInventory.h"
#include "ZeldaWeapons.h"
#include "SwordCombat.h"
#include "SaveProfile.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
int main(){
    auto key=InventoryProfileKey("Save",0,123456,0,0);
    assert(key.size()==32 && key==InventoryProfileKey("Save",0,123456,0,0));
    assert(key!=InventoryProfileKey("Save",1,123456,0,0));
    assert(key!=InventoryProfileKey("Save",0,123457,0,0));
    assert(key!=InventoryProfileKey("CoopSaves/host/0-0",0,123456,0,0));
    assert(key!=InventoryProfileKey("Save",0,123456,1,0));
    assert(key!=InventoryProfileKey("Save",0,123456,0,42));
    assert(InventoryProfileKey("Save",0,0,0,0)==InventoryProfileKey("Save",0,0,0,0));
    SaveContext save{};std::fill(std::begin(save.inventory.items),std::end(save.inventory.items),ITEM_NONE);
    std::fill(std::begin(save.inventory.dungeonKeys),std::end(save.inventory.dungeonKeys),-1);
    save.inventory.items[SLOT_HOOKSHOT]=ITEM_LONGSHOT;save.inventory.items[SLOT_BOOMERANG]=ITEM_BOOMERANG;
    save.inventory.items[SLOT_BOTTLE_1]=save.inventory.items[SLOT_BOTTLE_2]=ITEM_BOTTLE;
    save.inventory.items[SLOT_BOW]=ITEM_BOW;save.inventory.ammo[SLOT_BOW]=30;
    save.inventory.items[SLOT_BOMB]=ITEM_BOMB;save.inventory.ammo[SLOT_BOMB]=12;
    save.inventory.equipment=EQUIP_FLAG_SWORD_KOKIRI|EQUIP_FLAG_SHIELD_MIRROR|EQUIP_FLAG_BOOTS_IRON;
    save.inventory.questItems=(1<<QUEST_MEDALLION_FIRE)|(1<<QUEST_SONG_TIME)|(1<<QUEST_ZORA_SAPPHIRE)|(2u<<28);
    save.inventory.gsTokens=50;save.inventory.dungeonItems[3]=5;save.inventory.dungeonKeys[3]=2;
    save.inventory.upgrades=(2<<UPG_QUIVER*3);save.isMagicAcquired=true;save.magic=32;
    save.healthCapacity=80;save.rupees=37;
    save.equips.buttonItems[0]=ITEM_SWORD_KOKIRI;save.equips.buttonItems[1]=ITEM_LONGSHOT;
    auto s=ZeldaInventory(save,88,3);
    assert(s.counts[ITEM_HEART_CONTAINER]==2 && s.counts[ITEM_RUPEE_GREEN]==37);
    assert(ZeldaUsableItem(ITEM_SWORD_KNIFE)==ITEM_SWORD_BGS);
    assert(s.session==88&&s.flags==1&&s.magic==32);
    assert(s.counts[ITEM_LONGSHOT]==1&&s.counts[ITEM_HOOKSHOT]==0&&s.counts[ITEM_BOOMERANG]==1);
    assert(s.counts[ITEM_BOTTLE]==2&&s.counts[ITEM_BOMB]==12&&s.counts[ITEM_ARROWS_SMALL]==30);
    assert(s.counts[ITEM_SWORD_KOKIRI]==1&&s.counts[ITEM_SHIELD_MIRROR]==1&&s.counts[ITEM_BOOTS_IRON]==1);
    assert(s.counts[ITEM_MEDALLION_FIRE]==1&&s.counts[ITEM_SONG_TIME]==1&&s.counts[ITEM_ZORA_SAPPHIRE]==1);
    assert(s.counts[ITEM_SKULL_TOKEN]==50&&s.counts[ITEM_HEART_PIECE]==2&&s.counts[ITEM_QUIVER_40]==1);
    assert(s.counts[ITEM_KEY_SMALL]==2&&s.counts[ITEM_KEY_BOSS]==1&&s.counts[ITEM_DUNGEON_MAP]==1);
    assert(s.counts[ITEM_COMPASS]==0&&s.counts[ITEM_SINGLE_MAGIC]==1);
    assert(ZeldaItemOwned(s,ITEM_LONGSHOT)&&!ZeldaItemOwned(s,ITEM_HOOKSHOT));
    auto emptyExplosives=s;emptyExplosives.counts[ITEM_BOMB]=0;
    assert(ZeldaItemOwned(emptyExplosives,ITEM_BOMB));
    assert(!ZeldaItemOwned(emptyExplosives,ITEM_BOMBCHU));
    emptyExplosives.slots[SLOT_BOMBCHU]=ITEM_BOMBCHU;
    assert(ZeldaItemOwned(emptyExplosives,ITEM_BOMBCHU));
    assert(!ZeldaItemOwned(s,ITEM_BOW_ARROW_FIRE));s.counts[ITEM_ARROW_FIRE]=1;assert(ZeldaItemOwned(s,ITEM_BOW_ARROW_FIRE));
    assert(ZeldaUsableItem(ITEM_ARROW_ICE)==ITEM_BOW_ARROW_ICE);
    assert(ZeldaInventory(save,89,99).counts[ITEM_KEY_SMALL]==0);
    assert(s.buttonItems[0]==ITEM_SWORD_KOKIRI&&s.buttonItems[1]==ITEM_LONGSHOT);
    assert(ConsumeZeldaShot(save,ITEM_BOW)&&save.inventory.ammo[SLOT_BOW]==29);
    save.inventory.items[SLOT_ARROW_FIRE]=ITEM_ARROW_FIRE;save.magic=3;
    assert(!ConsumeZeldaShot(save,ITEM_BOW_ARROW_FIRE)&&save.inventory.ammo[SLOT_BOW]==29);
    save.magic=8;assert(ConsumeZeldaShot(save,ITEM_BOW_ARROW_FIRE)&&save.magic==4);
    save.inventory.ammo[SLOT_BOW]=0;assert(!ConsumeZeldaShot(save,ITEM_BOW));
    assert(ZeldaDamageFlag(ITEM_SLINGSHOT)==DMG_SLINGSHOT&&ZeldaDamageFlag(ITEM_SWORD_BGS)==DMG_SLASH_GIANT);
    assert(ZeldaDamageFlag(ITEM_BOW_ARROW_ICE)==DMG_ARROW_ICE&&ZeldaDamageFlag(ITEM_HAMMER)==DMG_HAMMER_SWING);
    assert(ZeldaDamageFlag(ITEM_SWORD_KOKIRI,true)==DMG_JUMP_KOKIRI);
    assert(ZeldaDamageFlag(ITEM_SWORD_MASTER,true)==DMG_JUMP_MASTER);
    assert(ZeldaDamageFlag(ITEM_SWORD_BGS,true)==DMG_JUMP_GIANT);
    assert(ZeldaDamageFlag(ITEM_SWORD_KNIFE)==DMG_SLASH_KOKIRI);
    assert(ZeldaDamageFlag(ITEM_SWORD_KNIFE,true)==DMG_JUMP_KOKIRI);
    assert(ZeldaDamageFlag(ITEM_STICK,true)==DMG_JUMP_MASTER);
    assert(ZeldaDamageFlag(ITEM_HAMMER,true)==DMG_HAMMER_JUMP);
    assert(ZeldaDamageFlag(ITEM_BOW,true)==DMG_ARROW_NORMAL);
    for(unsigned tool:{ITEM_HOOKSHOT,ITEM_LONGSHOT,ITEM_BOOMERANG})assert(NativeProjectileTool(tool)&&!MinecraftWeapon(tool));
    assert(MinecraftWeapon(ITEM_SLINGSHOT)&&MinecraftWeapon(ITEM_SHIELD_MIRROR)&&!MinecraftWeapon(ITEM_OCARINA_TIME));
    assert(SpinDamageFlag(ITEM_SWORD_KOKIRI,1)==DMG_SPIN_KOKIRI);
    assert(NativeSpinBlade(ITEM_SWORD_MASTER)==1);
    assert(NativeSpinBlade(ITEM_SWORD_KOKIRI)==2);
    assert(NativeSpinBlade(ITEM_SWORD_BGS)==3 && NativeSpinBlade(ITEM_SWORD_KNIFE)==3);
    assert(SpinDamageFlag(ITEM_SWORD_MASTER,2)==DMG_SPIN_MASTER);
    assert(SpinDamageFlag(ITEM_SWORD_BGS,3)==DMG_JUMP_GIANT);
    assert(SpinDamageFlag(ITEM_SWORD_KNIFE,3)==DMG_JUMP_GIANT);
    assert(ZeldaSword(ITEM_SWORD_MASTER)&&!ZeldaSword(ITEM_STICK));
    for(Point from: {Point{0,0,0},Point{310,-90,-275},Point{-270,210,340}}) {
        Point to{12,120,-18};auto aim=OrbAim(from,to);
        double pitch=aim.x*3.141592653589793/32768.0,yaw=aim.y*3.141592653589793/32768.0;
        Point direction{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
        double dx=to.x-from.x,dy=to.y-from.y,dz=to.z-from.z,len=std::sqrt(dx*dx+dy*dy+dz*dz);
        assert((direction.x*dx+direction.y*dy+direction.z*dz)/len>0.9999999);
    }
    assert(std::abs(SpinRadius(3,false)/SpinRadius(3,true)-44.0/68.0)<1e-9);
    std::cout<<"PASS: native orb current-origin aim and all sword spin/charged flags\n";
    std::cout<<"PASS: native item inventory, bottles, ammo, upgrades, quests, equipment, dungeon keys and ownership\n";
}
