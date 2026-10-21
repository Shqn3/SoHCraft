#include <fstream>
#include <sstream>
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
    if(argc<5) return 2;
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
        if(!skyRead() || std::string(argv[4])=="status")return;
        if((mc.flags&proto::kMcInWorld) && renderedEpoch!=sky.collisionEpoch) {
            struct {proto::RenTexture header;unsigned color;} texture{{1,1,1,0},0xFFFFFFFF};
            struct {proto::RenAvatar header;proto::RenBatch batch;proto::RenVertex vertices[3];} avatar{{1,3},{1,0,3,0},
                {{-.3f,0,0,0,0,0xFFFFFFFF,0xF0F,0},{.3f,0,0,1,0,0xFFFFFFFF,0xF0F,0},{0,1.8f,0,0.5f,1,0xFFFFFFFF,0xF0F,0}}};
            renderPacket(proto::kRenTexture,&texture,sizeof(texture));renderPacket(proto::kRenAvatar,&avatar,sizeof(avatar));
            renderedEpoch=sky.collisionEpoch;
        }
        if(followNative || (sky.flags&proto::kSkyNativePlayer)) {mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;}
        mc.teleportAck=sky.teleportSeq;mc.healthSession=sky.healthSession;mc.healthRevision=sky.healthRevision;
        mc.health=sky.health;mc.maxHealth=sky.maxHealth;mc.eyeHeight=1.62;mc.fovDeg=70;mc.cameraMode=0;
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
    if(std::string(argv[4])=="status"){followNative=true;mc.flags=0;}
    if(!wait([&]{return (sky.flags&proto::kSkyInGame) && !(sky.flags&proto::kSkyLoading);},60000))return 8;


    auto actors=[&](auto callback) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512 && at;++i) {Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);at=reinterpret_cast<uintptr_t>(a.next);}
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    if(std::string(argv[4])!="status")wait([]{return false;},6500);

    auto item=[&](unsigned id,unsigned flags){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvZeldaItem;event.formId=id;event.flags=flags;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };

    auto status=[&] {
        std::cout<<"scene="<<play.sceneNum<<" room="<<int(play.roomCtx.curRoom.num)<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" floor="<<player.actor.floorHeight<<" bg="<<player.actor.floorBgId<<" flags="<<std::hex<<player.stateFlags1<<","<<player.stateFlags2<<","<<player.stateFlags3<<" action="<<reinterpret_cast<uintptr_t>(player.actionFunc)-reinterpret_cast<uintptr_t>(module.modBaseAddr)+0x140000000ull<<" sky="<<sky.flags<<std::dec<<" ledge="<<player.ledgeClimbType<<","<<player.yDistToLedge<<" held="<<int(player.heldItemAction)<<" water="<<player.actor.yDistToWater<<"\n";
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_BG_MIZU_MOVEBG||a.id==ACTOR_OBJ_HSBLOCK||a.id==ACTOR_ARMS_HOOK) {
            std::cout<<" actor="<<a.id<<" params="<<a.params<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z;
            if(a.id==ACTOR_ARMS_HOOK){ArmsHook h{};read(at,&h,sizeof(h));std::cout<<" timer="<<int(h.timer)<<" attached="<<h.grabbed;}
            std::cout<<"\n";
        }});std::cout<<std::flush;
    };
    if(std::string(argv[4])=="status"){status();return 0;}
    auto pos=ToMinecraft({std::stod(argv[5]),std::stod(argv[6]),std::stod(argv[7])},sky.worldId);mc.x=pos.x;mc.y=pos.y;mc.z=pos.z;
    if(std::string(argv[4])=="water"){mc.flags|=proto::kMcSwimming;mc.flags&=~proto::kMcOnGround;}
    unsigned toolId=save.inventory.items[SLOT_HOOKSHOT];
    wait([]{return false;},1500);status();item(toolId,1);wait([]{return false;},150);
    if(std::string(argv[4])=="platform"){
        Actor target{};actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_BG_MIZU_MOVEBG&&a.params==29184)target=a;});
        auto pos=ToMinecraft({target.world.pos.x-150,target.world.pos.y-70,target.world.pos.z},sky.worldId);mc.x=pos.x;mc.y=pos.y;mc.z=pos.z;
        std::ofstream("aim.txt")<<"-90 0";wait([]{return false;},600);
    }
    item(toolId,2);mc.flags|=proto::kMcZeldaUse;
    bool shot=false,wetShot=false,pull=false,recovery=false,climb=false,restored=false;uintptr_t previous=0,previousUpper=0;int lastTimer=-1,lastHeld=-1;float maxY=player.actor.world.pos.y;
    auto until=Clock::now()+std::chrono::seconds(12);
    while(Clock::now()<until) {
        pump();if(snapshot()) {
            actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_ARMS_HOOK){ArmsHook h{};read(at,&h,sizeof(h));shot|=h.timer>0;wetShot|=h.timer>0&&(player.stateFlags1&PLAYER_STATE1_IN_WATER)&&player.actor.yDistToWater>50&&!(player.actor.bgCheckFlags&1);if(lastTimer!=h.timer){lastTimer=h.timer;std::cout<<"hook timer="<<h.timer<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" grabbed="<<h.grabbed<<std::endl;}}});
            pull|=(player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT)!=0;
            recovery|=pull&&(sky.flags&proto::kSkyHookshotMovement)&&!(player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
            climb|=(player.stateFlags1&(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE))!=0;
            restored|=recovery&&!(sky.flags&proto::kSkyNativePlayer);
            maxY=std::max(maxY,player.actor.world.pos.y);
            if(previous!=reinterpret_cast<uintptr_t>(player.actionFunc)||previousUpper!=reinterpret_cast<uintptr_t>(player.upperActionFunc)||lastHeld!=player.heldItemAction){previous=reinterpret_cast<uintptr_t>(player.actionFunc);previousUpper=reinterpret_cast<uintptr_t>(player.upperActionFunc);lastHeld=player.heldItemAction;status();std::cout<<" item="<<int(player.heldItemId)<<" action="<<int(player.itemAction)<<" upper="<<std::hex<<previousUpper-reinterpret_cast<uintptr_t>(module.modBaseAddr)+0x140000000ull<<std::dec<<" upperFrame="<<player.upperSkelAnime.curFrame<<" changing="<<bool(player.stateFlags1&PLAYER_STATE1_START_CHANGING_HELD_ITEM)<<" cs="<<int(player.csAction)<<" health="<<save.health<<std::endl;}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    mc.flags&=~proto::kMcZeldaUse;item(toolId,8);status();
    std::cout<<"RESULT shot="<<shot<<" pull="<<pull<<" recovery="<<recovery<<" climb="<<climb<<" restored="<<restored<<" maxY="<<maxY<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;
    if(std::string(argv[4])=="platform"){
        if(!(shot&&pull&&recovery&&climb&&restored&&std::abs(player.actor.world.pos.y-player.actor.floorHeight)<1)){std::cerr<<"FAIL platform grapple/climb/handoff"<<std::endl;return 1;}
        std::cout<<"PASS native Water Temple platform latch, original hang/climb and grounded Steve handoff without crouch"<<std::endl;
    }else if(std::string(argv[4])=="water"){
        if(!wetShot){std::cerr<<"FAIL off-floor underwater shot"<<std::endl;return 1;}
        std::cout<<"PASS original hook fires underwater while Link is off the floor"<<std::endl;
    }
    return shot?0:1;
}
