#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Rd/z_en_rd.h"
#include "src/overlays/actors/ovl_En_Mb/z_en_mb.h"
#include "src/overlays/actors/ovl_En_Sw/z_en_sw.h"
#include "src/overlays/actors/ovl_En_Door/z_en_door.h"
#include "src/overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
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
    proto::SkyState sky{};proto::McState mc{};bool followNative=false,tamperMotion=false;unsigned renderedEpoch=~0u;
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
        if(!tamperMotion && (followNative || (sky.flags&proto::kSkyNativePlayer))) {mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;}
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
    if(!wait([&]{return (sky.flags&proto::kSkyInGame);},15000))return 8;

    auto actors=[&](auto callback) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512&&at;++i) {
                Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);at=reinterpret_cast<uintptr_t>(a.next);
            }
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    wait([]{return false;},2500);
    std::string mode=argv[4];
    if(mode=="inspect") {
        DWORD foregroundPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
        std::cout<<"Sky flags="<<sky.flags<<" foreground="<<foregroundPid<<" host="<<header->skyrimPid<<" state flags="<<player.stateFlags1<<","<<player.stateFlags2<<" freeze="<<player.actor.freezeTimer<<" health="<<save.health<<std::endl;
        actors([&](uintptr_t,Actor a){std::cout<<"Actor "<<std::hex<<a.id<<std::dec<<" category="<<int(a.category)<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" yaw="<<a.shape.rot.y<<" rot="<<a.shape.rot.x<<","<<a.shape.rot.z<<" params="<<a.params<<std::endl;});
        std::cout<<"Scene="<<play.sceneNum<<" room="<<int(play.roomCtx.curRoom.num)<<" age="<<save.linkAge<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<std::endl;
    } else if(mode=="redead") {
        Actor enemy{};bool found=false;
        actors([&](uintptr_t,Actor a){if(a.id==ACTOR_EN_RD&&a.world.pos.x>200){enemy=a;found=true;}});
        if(!found){std::cerr<<"FAIL no ReDead in room\n";return 1;}
        double angle=enemy.shape.rot.y*3.141592653589793/32768;
        auto p=ToMinecraft({enemy.world.pos.x+140*std::sin(angle),enemy.world.pos.y,enemy.world.pos.z+140*std::cos(angle)},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;
        wait([]{return false;},250);mc.z-=0.3; // Approach on foot after the fixture teleport.
        if(!wait([&]{return player.actor.freezeTimer>10&&(sky.flags&proto::kSkyEnemyMovement);},10000)) {
            std::cerr<<"FAIL no native ReDead freeze, timer="<<player.actor.freezeTimer<<" flags="<<sky.flags<<" position="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<std::endl;return 1;
        }
        auto frozen=player.actor.world.pos;tamperMotion=true;mc.x+=5;mc.z+=5;
        bool moved=false;wait([&]{if(std::hypot(player.actor.world.pos.x-frozen.x,player.actor.world.pos.z-frozen.z)>0.1)moved=true;return false;},450);
        if(moved){std::cerr<<"FAIL Minecraft overwrote native freeze position\n";return 1;}
        tamperMotion=false;
        if(!wait([&]{return player.actor.freezeTimer==0&&!(sky.flags&proto::kSkyNativePlayer);},6000)) {std::cerr<<"FAIL freeze did not expire\n";return 1;}
        mc.x+=2;mc.z+=2;
        if(!wait([&]{return std::hypot(player.actor.world.pos.x-frozen.x,player.actor.world.pos.z-frozen.z)>30;},2000)) {std::cerr<<"FAIL movement did not return after freeze\n";return 1;}
        std::cout<<"PASS actual ReDead proximity scream freezes native/Steve pose despite attempted Minecraft movement; original timer expires and Minecraft control resumes\n";
    } else if(mode=="moblin") {
        Actor enemy{};uintptr_t enemyPtr=0;
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_MB&&a.params==0){enemy=a;enemyPtr=at;}});
        if(!enemyPtr){std::cerr<<"FAIL no Club Moblin\n";return 1;}
        double angle=enemy.shape.rot.y*3.141592653589793/32768;
        auto p=ToMinecraft({enemy.world.pos.x+250*std::sin(angle),enemy.world.pos.y,enemy.world.pos.z+250*std::cos(angle)},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;auto start=ToZelda(p,sky.worldId);
        float speed=0,peak=0,displacement=0;bool damaged=false;
        bool done=wait([&]{
            if((sky.flags&proto::kSkyEnemyMovement)&&(player.stateFlags1&PLAYER_STATE1_DAMAGED)) {
                damaged=true;speed=std::max(speed,player.actor.speedXZ);peak=std::max(peak,player.actor.velocity.y);
                displacement=std::max(displacement,float(std::hypot(player.actor.world.pos.x-start.x,player.actor.world.pos.z-start.z)));
            }
            return damaged&&!(sky.flags&proto::kSkyNativePlayer)&&!(player.stateFlags1&PLAYER_STATE1_DAMAGED);
        },20000);
        std::cout<<"Club Moblin native flight speed="<<speed<<" peak y velocity="<<peak<<" displacement="<<displacement<<"\n";
        if(!done||speed<3||peak<1||displacement<30){std::cerr<<"FAIL native Club Moblin launch/recovery flags="<<sky.flags<<" damaged="<<damaged<<std::endl;return 1;}
        std::cout<<"PASS actual Club Moblin club hit launches Steve with original native impulse, travels beyond stationary Minecraft pose, and completes native recovery\n";
    } else if(mode=="skullwall") {
        uintptr_t enemyPtr=0;EnSw wall{};
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_SW&&a.params==0){enemyPtr=at;}});
        if(!enemyPtr||!read(enemyPtr,&wall,sizeof(wall))){std::cerr<<"FAIL no Skullwalltula\n";return 1;}
        auto original=wall.actionFunc;
        std::cout<<"Skullwall native pos="<<wall.actor.world.pos.x<<","<<wall.actor.world.pos.y<<","<<wall.actor.world.pos.z<<" rotX="<<wall.actor.shape.rot.x<<" yaw="<<wall.actor.shape.rot.y<<std::endl;
        // In the wall plane, below its feet. Preserve the original native LOS/angle tests.
        double angle=wall.actor.shape.rot.z*3.141592653589793/32768;
        double tangent=wall.actor.wallYaw*3.141592653589793/32768+3.141592653589793/2;
        auto p=ToMinecraft({wall.actor.world.pos.x+70*std::sin(angle)*std::sin(tangent),wall.actor.world.pos.y-70*std::cos(angle),wall.actor.world.pos.z+70*std::sin(angle)*std::cos(tangent)},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;mc.flags=proto::kMcInWorld|proto::kMcClimbing;
        bool climbed=false;
        bool attack=wait([&]{mc.y+=0.02;climbed|=(player.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER)!=0;
            return read(enemyPtr,&wall,sizeof(wall))&&wall.actionFunc!=original;},5000);
        if(!attack||!climbed){std::cerr<<"FAIL no native Skullwalltula targeting, climb="<<climbed<<" player flags="<<player.stateFlags1<<std::endl;return 1;}
        mc.flags=proto::kMcInWorld|proto::kMcOnGround;
        if(!wait([&]{return !(player.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER);},1500)){std::cerr<<"FAIL borrowed climb flag stuck\n";return 1;}
        std::cout<<"PASS actual Skullwalltula native attack selection sees Steve climbing; leaving vines clears borrowed ladder state\n";
    }
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
