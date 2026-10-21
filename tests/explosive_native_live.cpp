#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"
#include "src/overlays/actors/ovl_En_Door/z_en_door.h"
#include "src/overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
#include "src/overlays/actors/ovl_Bg_Ydan_Sp/z_bg_ydan_sp.h"
#include "src/overlays/actors/ovl_En_Nutsball/z_en_nutsball.h"
#include "Protocol.h"
#include "Coordinates.h"
#include "ShieldGeometry.h"
#include "NativeExplosives.h"
#include "src/overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "src/overlays/actors/ovl_En_Bom_Chu/z_en_bom_chu.h"
#include "src/overlays/actors/ovl_En_Si/z_en_si.h"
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
    if(header->version!=proto::kVersion || (header->mcPid && GetTickCount64()-header->mcHeartbeatMs<3000)) return 5;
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
        mc.health=sky.health;mc.maxHealth=sky.maxHealth;mc.eyeHeight=mc.eyeHeight>0?mc.eyeHeight:1.43;mc.fovDeg=70;mc.cameraMode=1;mc.cameraDistance=4;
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
            for(int i=0;i<512 && at;++i) {
                Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);
                at=reinterpret_cast<uintptr_t>(a.next);
            }
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    wait([&]{return player.actor.bgCheckFlags&1;},2000);
    // Complete first connection/world reset before beginning airborne motion.
    std::cout<<"READY focus isolated gameplay window"<<std::endl; wait([]{return false;},10000); if(!wait([&]{return !(sky.flags&proto::kSkyLoading);},60000))return 8;


    std::string mode=argv[4];bool chu=mode=="bombchu",place=mode=="bomb-place";
    unsigned id=chu?ITEM_BOMBCHU:ITEM_BOMB;int ammoSlot=chu?SLOT_BOMBCHU:SLOT_BOMB;
    auto event=[&](unsigned type,unsigned formId=0,unsigned flags=0) {
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent ev{};ev.type=type;ev.formId=formId;ev.flags=flags;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(ev),&ev,sizeof(ev));InterlockedExchange64(head,h+1);
    };
    auto equipped=[&]{return std::find(std::begin(save.equips.buttonItems),std::end(save.equips.buttonItems),id)!=std::end(save.equips.buttonItems);};
    if(!equipped()) {
        event(proto::kEvNativeInventory);
        if(!wait([&]{return play.pauseCtx.state==6;},15000)){std::cerr<<"FAIL native inventory did not open\n";return 1;}
        std::cout<<"READY equip Bombchu to native C button; inventory cursor="<<play.pauseCtx.cursorX[0]<<","<<play.pauseCtx.cursorY[0]<<std::endl;
        if(!wait(equipped,180000)){std::cerr<<"FAIL Bombchu not equipped through actual pause inventory\n";return 1;}
        std::cout<<"PASS Bombchu assigned through actual native pause inventory\n";
        event(proto::kEvNativeInventory);if(!wait([&]{return !play.pauseCtx.state;},10000))return 1;
        wait([]{return false;},300);
    }
    if(save.inventory.items[ammoSlot]!=id||save.inventory.ammo[ammoSlot]<=0){std::cerr<<"FAIL isolated debug save lacks ammo\n";return 1;}
    int originalAmmo=save.inventory.ammo[ammoSlot];
    event(proto::kEvZeldaItem,id,1);wait([]{return false;},150);
    mc.flags|=proto::kMcZeldaUse;event(proto::kEvZeldaItem,id,2);
    if(!wait([&]{return player.heldActor && (player.stateFlags1&PLAYER_STATE1_CARRYING_ACTOR);},5000)) {
        std::cerr<<"FAIL no held explosive action="<<int(player.heldItemAction)<<" ammo="<<int(save.inventory.ammo[ammoSlot])<<std::endl;return 1;
    }
    uintptr_t explosivePtr=reinterpret_cast<uintptr_t>(player.heldActor);Actor explosive{};
    if(!read(explosivePtr,&explosive,sizeof(explosive))||explosive.id!=(chu?ACTOR_EN_BOM_CHU:ACTOR_EN_BOM))return 1;
    if(save.inventory.ammo[ammoSlot]!=originalAmmo-1){std::cerr<<"FAIL ammo not consumed once\n";return 1;}
    std::cout<<"PASS first press creates original held "<<mode<<" and spends one native ammo\n";
    bool badControl=false,badPose=false;unsigned samples=0;
    mc.x+=0.25;
    wait([&]{
        ++samples;badControl|=(sky.flags&(proto::kSkyNativeCamera|proto::kSkyNativePlayer|proto::kSkyLoading))!=0;
        if(samples>5&&read(explosivePtr,&explosive,sizeof(explosive))) {
            badPose|=std::abs(explosive.world.pos.x-player.actor.world.pos.x)>0.1f ||
                std::abs(explosive.world.pos.y-(player.actor.world.pos.y+mc.eyeHeight*40+12))>0.1f ||
                std::abs(explosive.world.pos.z-player.actor.world.pos.z)>0.1f;
        }
        return false;
    },650);
    if(badControl){std::cerr<<"FAIL explosive carry hands Minecraft view/control to native Link\n";return 1;}
    if(badPose){std::cerr<<"FAIL held explosive drifts from Steve's head during movement\n";return 1;}
    if(save.inventory.ammo[ammoSlot]!=originalAmmo-1){std::cerr<<"FAIL holding use consumes another explosive\n";return 1;}
    std::cout<<"PASS held use preserves Minecraft camera/control, head pose and one-ammo cost\n";
    mc.flags&=~proto::kMcZeldaUse;event(proto::kEvZeldaItem,id,8);wait([]{return false;},180);
    if(!player.heldActor){std::cerr<<"FAIL releasing first press prematurely drops explosive\n";return 1;}
    std::cout<<"PASS first button release keeps explosive carried\n";
    if(place){mc.flags|=proto::kMcSneaking;mc.eyeHeight=0.93;wait([]{return false;},150);}
    mc.flags|=proto::kMcZeldaUse;event(proto::kEvZeldaItem,id,2);
    if(!wait([&]{return read(explosivePtr,&explosive,sizeof(explosive))&&!explosive.parent&&!player.heldActor;},5000)) {
        std::cerr<<"FAIL second press did not release native explosive; frame="<<player.skelAnime.curFrame<<std::endl;return 1;
    }
    Point released{explosive.world.pos.x,explosive.world.pos.y,explosive.world.pos.z};
    if(!chu&&!place && (explosive.speedXZ<7||explosive.velocity.y<=0)) {
        std::cerr<<"FAIL stationary bomb was placed instead of thrown; speed="<<explosive.speedXZ<<" vertical="<<explosive.velocity.y<<std::endl;return 1;
    }
    if(place && (explosive.speedXZ!=0||std::abs(explosive.world.pos.y-player.actor.world.pos.y)>3)) {
        std::cerr<<"FAIL crouched bomb was not placed at feet\n";return 1;
    }
    if(!place&&!wait([&]{return read(explosivePtr,&explosive,sizeof(explosive))&&std::hypot(explosive.world.pos.x-released.x,explosive.world.pos.z-released.z)>32;},1500)) {
        std::cerr<<"FAIL released explosive does not move\n";return 1;
    }
    if(chu && (!explosive.floorPoly||explosive.speedXZ<7)){std::cerr<<"FAIL Bombchu did not enter native surface movement\n";return 1;}
    if((sky.flags&(proto::kSkyNativeCamera|proto::kSkyNativePlayer|proto::kSkyLoading))||player.unk_6AD) {
        std::cerr<<"FAIL explosive release switched to native first-person control\n";return 1;
    }
    if(save.inventory.ammo[ammoSlot]!=originalAmmo-1){std::cerr<<"FAIL throw/deploy spends another ammo\n";return 1;}
    std::cout<<"PASS second press "<<(chu?"deploys surface-moving Bombchu":place?"places crouched bomb":"throws stationary bomb")<<" with Minecraft view/control\n";
    mc.flags&=~(proto::kMcZeldaUse|proto::kMcSneaking);mc.x+=12;
    bool exploded=wait([&]{bool found=false;actors([&](uintptr_t,Actor a){found|=a.id==ACTOR_EN_BOM&&a.params==BOMB_EXPLOSION;});return found;},8000);
    if(!exploded){std::cerr<<"FAIL original explosive fuse did not explode\n";return 1;}
    std::cout<<"PASS original native fuse/explosion completes\nPASS DONE "<<mode<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
