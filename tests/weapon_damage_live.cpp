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
    if(!wait([&]{return (sky.flags&proto::kSkyInGame) && !(sky.flags&proto::kSkyLoading);},60000))return 8;


    auto actors=[&](auto callback) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512 && at;++i) {Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);at=reinterpret_cast<uintptr_t>(a.next);}
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    wait([]{return false;},6500);

    auto item=[&](unsigned id,unsigned flags){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvZeldaItem;event.formId=id;event.flags=flags;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };

    auto move=[&](Point at){auto q=ToMinecraft(at,sky.worldId);mc.x=q.x;mc.y=q.y;mc.z=q.z;};
    if(play.sceneNum!=SCENE_WATER_TEMPLE||play.roomCtx.curRoom.num!=13||std::abs(player.actor.world.pos.y-1040)>5){
        std::cerr<<"FAIL unsafe fixture start: scene="<<play.sceneNum<<" room="<<int(play.roomCtx.curRoom.num)<<" y="<<player.actor.world.pos.y<<std::endl;return 1;}
    std::cout<<"PASS disposable fixture starts on the actual Dark Link room floor"<<std::endl;
    move({-3020,1040,-2680});wait([]{return false;},500);move({-3120,1040,-2080});
    uintptr_t darkPtr=0;Player dark{};
    auto darkRead=[&](){actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_TORCH2)darkPtr=at;});return darkPtr&&read(darkPtr,&dark,sizeof(dark));};
    if(!wait(darkRead,10000)){std::cerr<<"FAIL original room did not spawn Dark Link"<<std::endl;return 1;}
    int initial=dark.actor.colChkInfo.health;
    if(initial!=20){std::cerr<<"FAIL unexpected original Dark Link health="<<initial<<std::endl;return 1;}
    std::cout<<"PASS original room spawns Dark Link with native health "<<initial<<std::endl;
    auto hit=[&](unsigned flags,float amount,int expected,bool spin=false){
        int before=dark.actor.colChkInfo.health;unsigned form=0;
        auto until=Clock::now()+std::chrono::seconds(8);
        while(Clock::now()<until){
            if(!darkRead())return false;
            if(dark.actor.colChkInfo.health<before){int delta=before-dark.actor.colChkInfo.health;
                std::cout<<"hit flags="<<flags<<" MinecraftDamage="<<amount<<" nativeDamage="<<delta<<" remaining="<<int(dark.actor.colChkInfo.health)<<std::endl;
                return delta==expected;}
            if(dark.invincibilityTimer!=0||(dark.stateFlags1&PLAYER_STATE1_DAMAGED)){wait([]{return false;},200);continue;}
            // Stay outside Dark Link's melee range but inside the bridge's hit range.
            move({dark.actor.world.pos.x+(spin?100:200),dark.actor.world.pos.y,dark.actor.world.pos.z});
            wait([]{return false;},100);
            auto* table=reinterpret_cast<proto::ActorTable*>(base+proto::kOffActorTable);
            for(unsigned i=0;i<std::min(table->count,proto::kMaxActors);++i){
                auto& a=table->actors[i];auto q=ToZelda({a.x,a.y,a.z},sky.worldId);
                if(std::hypot(q.x-dark.actor.world.pos.x,q.z-dark.actor.world.pos.z)<70)form=a.formId;
            }
            if(!form){wait([]{return false;},100);continue;}
            auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto h=InterlockedCompareExchange64(head,0,0);
            proto::McEvent ev{};ev.type=spin?proto::kEvZeldaSpin:proto::kEvHitActor;ev.formId=form;ev.a=amount;ev.flags=spin?flags:flags|proto::kHitZelda;ev.weapon=ITEM_SWORD_MASTER;
            std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(ev),&ev,sizeof(ev));InterlockedExchange64(head,h+1);
            wait([]{return false;},120);
        }
        std::cerr<<"FAIL native hit did not land flags="<<flags<<" sky="<<sky.flags<<" invincible="<<dark.invincibilityTimer<<std::endl;return false;
    };
    if(!hit(0,7,2)){std::cerr<<"FAIL first normal slash"<<std::endl;return 1;}
    if(!hit(0,30,2)){std::cerr<<"FAIL second normal slash"<<std::endl;return 1;}
    if(dark.actor.colChkInfo.health!=16){std::cerr<<"FAIL two regular hits"<<std::endl;return 1;}
    std::cout<<"PASS two Master Sword normal hits each deal native slash damage and leave Dark Link alive"<<std::endl;
    if(!hit(proto::kHitCritical,10.5f,4)){std::cerr<<"FAIL critical jumpslash"<<std::endl;return 1;}
    std::cout<<"PASS Minecraft critical uses native Master Sword jump attack damage"<<std::endl;
    if(!hit(0,1000,2)){std::cerr<<"FAIL Minecraft scaling leaked"<<std::endl;return 1;}
    std::cout<<"PASS Minecraft damage magnitude cannot overwrite Zelda damage"<<std::endl;
    item(ITEM_SWORD_MASTER,1);wait([]{return false;},200);
    if(!hit(1,0,2,true)){std::cerr<<"FAIL quick spin damage"<<std::endl;return 1;}
    std::cout<<"PASS Master Sword quick spin preserves native spin damage"<<std::endl;
    if(!hit(3,0,4,true)){std::cerr<<"FAIL charged spin damage"<<std::endl;return 1;}
    std::cout<<"PASS Master Sword full charged spin preserves native jump-category damage"<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
