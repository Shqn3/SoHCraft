#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"
#include "src/overlays/actors/ovl_En_Door/z_en_door.h"
#include "src/overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
#include "src/overlays/actors/ovl_Bg_Ydan_Sp/z_bg_ydan_sp.h"
#include "src/overlays/actors/ovl_En_Nutsball/z_en_nutsball.h"
#include "src/overlays/actors/ovl_Arms_Hook/z_arms_hook.h"
#include "src/overlays/actors/ovl_En_Arrow/z_en_arrow.h"
#include "src/overlays/actors/ovl_En_Boom/z_en_boom.h"
#include "Protocol.h"
#include "Coordinates.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <thread>
using namespace sohcraft;
using Clock=std::chrono::steady_clock;
int main(int argc,char** argv) {
    if(argc!=5) return 2;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,proto::kMappingName);
    if(!mapping) return 3;
    auto* base=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,proto::kMappingBytes));
    if(!base) return 4;
    auto* header=reinterpret_cast<proto::Header*>(base);
    if(header->version!=proto::kVersion || (std::string(argv[4])!="status" && header->mcPid && GetTickCount64()-header->mcHeartbeatMs<3000)) return 5;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,header->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process || !QueryFullProcessImageNameW(process,0,path,&size)
        || std::filesystem::path(path)!=std::filesystem::absolute(argv[3])) return 6;
    // Never write native process memory: all test control uses the mod's IPC.
    HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,header->skyrimPid);
    MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(modules,&module)) return 7;
    auto address=[&](const char* symbol){return std::stoull(symbol,nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);};
    uintptr_t globalPlay=address(argv[1]),globalSave=address(argv[2]);
    auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<void*>(addr),data,bytes,&got)&&got==bytes;};
    static PlayState play{};static SaveContext save{};Player player{};uintptr_t ptr=0,playerPtr=0;
    auto snapshot=[&](){
        if(!read(globalPlay,&ptr,sizeof(ptr)) || !ptr || !read(ptr,&play,sizeof(play)) || !read(globalSave,&save,sizeof(save)))return false;
        playerPtr=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head);
        return playerPtr && read(playerPtr,&player,sizeof(player));
    };
    if(std::string(argv[4])=="status") {
        if(!snapshot())return 9;
        std::cout<<"feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" yaw="<<player.actor.shape.rot.y<<" flags="<<std::hex<<player.stateFlags1<<","<<player.stateFlags2<<","<<player.stateFlags3<<" action="<<reinterpret_cast<uintptr_t>(player.actionFunc)-reinterpret_cast<uintptr_t>(module.modBaseAddr)+0x140000000ull<<std::dec<<" vars="<<player.av1.actionVar1<<","<<player.av2.actionVar2<<" animFrame="<<player.skelAnime.curFrame<<"/"<<player.skelAnime.endFrame<<" movement="<<player.skelAnime.movementFlags<<" velocity="<<player.linearVelocity<<std::endl;
        std::cout<<"focus="<<player.actor.focus.pos.x<<","<<player.actor.focus.pos.y<<","<<player.actor.focus.pos.z<<" boom flag="<<(bool)(player.stateFlags1&PLAYER_STATE1_BOOMERANG_THROWN)<<std::endl;
        for(auto& list:play.actorCtx.actorLists){auto at=reinterpret_cast<uintptr_t>(list.head);for(int i=0;i<512 && at;++i){Actor a{};if(!read(at,&a,sizeof(a)))break;if(a.id==ACTOR_EN_BOOM){EnBoom boom{};read(at,&boom,sizeof(boom));std::cout<<"Boom pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" timer="<<int(boom.returnTimer)<<" active="<<int(boom.activeTimer)<<" playerTarget="<<(boom.moveTo==reinterpret_cast<Actor*>(playerPtr))<<std::endl;}at=reinterpret_cast<uintptr_t>(a.next);}}
        return 0;
    }
    proto::SkyState sky{};proto::McState mc{};bool followNative=false;unsigned renderedEpoch=~0u;
    auto renderPacket=[&](unsigned type,const void* data,unsigned bytes) {
        auto* ring=base+proto::kOffRenderRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        unsigned total=(8+bytes+7)&~7;auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);
        if(h-t+total>proto::kRenRingDataBytes || h%proto::kRenRingDataBytes+total>proto::kRenRingDataBytes)return;
        unsigned hdr[]={type,bytes};auto* to=ring+proto::kRenRingDataOff+h%proto::kRenRingDataBytes;
        std::memcpy(to,hdr,8);std::memcpy(to+8,data,bytes);InterlockedExchange64(head,h+total);
    };
    auto skyRead=[&](){for(int attempt=0;attempt<20;++attempt) {
        auto seq=*reinterpret_cast<volatile LONG*>(base+proto::kOffSkyState);if(seq&1)continue;
        std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));MemoryBarrier();
        if(seq==*reinterpret_cast<volatile LONG*>(base+proto::kOffSkyState))return true;
    }return false;};
    auto pump=[&](){
        if(!skyRead())return;
        if((mc.flags&proto::kMcInWorld) && renderedEpoch!=sky.collisionEpoch) {
            struct {proto::RenTexture header;unsigned color;} texture{{1,1,1,0},0xFFFFFFFF};
            struct {proto::RenAvatar header;proto::RenBatch batch;proto::RenVertex vertices[3];} avatar{{1,3},{1,0,3,0},
                {{-.3f,0,0,0,0,0xFFFFFFFF,0xF0F,0},{.3f,0,0,1,0,0xFFFFFFFF,0xF0F,0},{0,1.8f,0,0.5f,1,0xFFFFFFFF,0xF0F,0}}};
            renderPacket(proto::kRenTexture,&texture,sizeof(texture));renderPacket(proto::kRenAvatar,&avatar,sizeof(avatar));
            renderedEpoch=sky.collisionEpoch;
        }
        if(followNative || (sky.flags&proto::kSkyNativePlayer)) {mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;}
        mc.teleportAck=sky.teleportSeq;mc.healthSession=sky.healthSession;mc.healthRevision=sky.healthRevision;
        mc.health=sky.health;mc.maxHealth=sky.maxHealth;mc.eyeHeight=1.62;mc.fovDeg=70;mc.cameraMode=1;
        auto* seq=reinterpret_cast<LONG*>(base+proto::kOffMcState);
        LONG before=InterlockedCompareExchange(seq,0,0);mc.seq=before+1;InterlockedExchange(seq,before+1);
        std::memcpy(base+proto::kOffMcState+4,reinterpret_cast<char*>(&mc)+4,sizeof(mc)-4);MemoryBarrier();InterlockedExchange(seq,before+2);
        header->mcPid=GetCurrentProcessId();InterlockedExchange64(reinterpret_cast<LONG64*>(&header->mcHeartbeatMs),GetTickCount64());
    };
    auto wait=[&](auto predicate,int ms){auto until=Clock::now()+std::chrono::milliseconds(ms);
        while(Clock::now()<until) {pump();if(snapshot() && predicate())return true;std::this_thread::sleep_for(std::chrono::milliseconds(16));}return false;};
    auto interact=[&](){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvNativeInteract;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));
        InterlockedExchange64(head,h+1);
    };
    if(!wait([&]{return (sky.flags&proto::kSkyInGame) && !(sky.flags&proto::kSkyLoading);},60000))return 8;


    auto actors=[&](auto callback) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512 && at;++i) {Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);at=reinterpret_cast<uintptr_t>(a.next);}
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    wait([]{return false;},2500);

    auto item=[&](unsigned id,unsigned flags){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvZeldaItem;event.formId=id;event.flags=flags;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };
    // The debug save is independent of the user's files. Observe it; never grant native items by memory writes.
    proto::InventoryState inv{};std::memcpy(&inv,base+proto::kOffInventory,sizeof(inv));
    std::cout<<"Scene="<<play.sceneNum<<" age="<<save.linkAge<<" hook="<<inv.counts[ITEM_HOOKSHOT]<<" long="<<inv.counts[ITEM_LONGSHOT]<<" boom="<<inv.counts[ITEM_BOOMERANG]<<" bow="<<inv.counts[ITEM_BOW]<<std::endl;
    unsigned id=std::stoul(argv[4]);
    if(id>=proto::kItemCount||!inv.counts[id]){std::cerr<<"FAIL test save does not own requested item"<<std::endl;return 10;}
    std::cout<<"Ready: focus the test game for native item activation"<<std::endl;
    wait([]{return false;},6000);
    auto originalCount=inv.counts[id];
    item(id,1);wait([]{return false;},700);item(id,2);
    bool action=wait([&]{
        if(id>=ITEM_SHIELD_DEKU && id<=ITEM_BOOTS_HOVER) {
            unsigned group=(id-ITEM_SHIELD_DEKU)/3+1,value=(id-ITEM_SHIELD_DEKU)%3+1;
            return ((save.equips.equipment>>(group*4))&15)==value;
        }
        if(id==ITEM_BOW) return player.heldItemAction==PLAYER_IA_BOW;
        if(id==ITEM_HOOKSHOT||id==ITEM_LONGSHOT) return player.heldItemAction==PLAYER_IA_HOOKSHOT||player.heldItemAction==PLAYER_IA_LONGSHOT;
        if(id==ITEM_BOOMERANG) return player.heldItemAction==PLAYER_IA_BOOMERANG;
        return player.heldItemAction!=PLAYER_IA_NONE;
    },6000);
    std::cout<<"action="<<int(player.heldItemAction)<<" item="<<int(player.heldItemId)<<" aim="<<int(player.unk_6AD)<<" flags="<<std::hex<<player.stateFlags1<<std::dec<<std::endl;
    if(!action){std::cerr<<"FAIL native item equip/use did not reach expected action"<<std::endl;return 1;}
    bool projectile=false;
    if(id==ITEM_BOOMERANG)projectile=wait([&]{bool found=false;actors([&](uintptr_t,Actor a){found|=a.id==ACTOR_EN_BOOM;});return found;},5000);
    if(id==ITEM_HOOKSHOT||id==ITEM_LONGSHOT)projectile=wait([&]{bool found=false;actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_ARMS_HOOK){ArmsHook hook{};if(read(at,&hook,sizeof(hook)))found|=hook.timer>0;}});return found;},5000);
    if(id==ITEM_BOW)projectile=wait([&]{bool found=false;actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_ARROW){EnArrow arrow{};if(read(at,&arrow,sizeof(arrow)))found|=arrow.actor.parent==nullptr && arrow.timer>0;}});return found;},5000);
    if(id==ITEM_BOOMERANG||id==ITEM_HOOKSHOT||id==ITEM_LONGSHOT||id==ITEM_BOW) {
        if(!projectile){std::cerr<<"FAIL native projectile actor not observed"<<std::endl;return 1;}
    }
    std::cout<<"PASS: native item "<<id<<" equip/use and fired original projectile"<<std::endl;
    // Keep observing a little longer to catch post-action faults.
    wait([]{return false;},3000);header->mcPid=0;header->mcHeartbeatMs=0;return 0;

}
