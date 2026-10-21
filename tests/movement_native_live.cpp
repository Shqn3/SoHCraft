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
    if(!wait([&]{return (sky.flags&proto::kSkyInGame) && !(sky.flags&proto::kSkyLoading);},15000))return 8;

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
    wait([]{return false;},2500);
    std::string mode=argv[4];
    if(mode=="inspect") {
        actors([&](uintptr_t,Actor a){std::cout<<"Actor "<<std::hex<<a.id<<std::dec<<" category="<<int(a.category)<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" yaw="<<a.shape.rot.y<<" params="<<a.params<<std::endl;});
        std::cout<<"Save age="<<save.linkAge<<" health="<<save.health<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" floor="<<player.actor.floorHeight<<" bg="<<player.actor.floorBgId<<std::endl;
    } else if(mode=="fall") {
        Point baseFeet{player.actor.world.pos.x,player.actor.floorHeight,player.actor.world.pos.z};
        auto pose=[&](double height,bool ground){auto p=ToMinecraft({baseFeet.x,baseFeet.y+height,baseFeet.z},sky.worldId);mc.x=p.x;mc.y=p.y;mc.z=p.z;mc.flags=proto::kMcInWorld|(ground?proto::kMcOnGround:0);};
        auto pause=[&](int ms){wait([]{return false;},ms);};
        int expected=save.health;
        for(auto [height,damage]:{std::pair{399.0,0},std::pair{450.0,8},std::pair{900.0,16}}) {
            pose(0,true);pause(2500);pose(height,false);pause(250);pose(100,false);pause(200);pose(0,true);
            expected-=damage;
            if(!wait([&]{return save.health==expected;},1800)) {std::cerr<<"FAILED fall "<<height<<" expected="<<expected<<" actual="<<save.health<<" distance="<<player.fallDistance<<" ground="<<player.actor.bgCheckFlags<<"\n";return 1;}
            pause(400);if(save.health!=expected){std::cerr<<"FAILED repeated fall damage\n";return 1;}
            std::cout<<"Native fall "<<height<<" applied "<<damage<<" health units exactly once"<<std::endl;
        }
        std::cout<<"PASS: actual native zero/half/full-heart falls and no repeated landing damage"<<std::endl;
    } else if(mode=="web") {
        uintptr_t webPtr=0;BgYdanSp web{};
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_BG_YDAN_SP && a.params==0) webPtr=at;});
        if(!webPtr || !read(webPtr,&web,sizeof(web))) {std::cerr<<"FAILED no floor web\n";return 1;}
        auto original=web.actionFunc;Point center{web.dyna.actor.world.pos.x,web.dyna.actor.home.pos.y,web.dyna.actor.world.pos.z};
        auto pose=[&](double height,bool ground){auto p=ToMinecraft({center.x,center.y+height,center.z},sky.worldId);mc.x=p.x;mc.y=p.y;mc.z=p.z;mc.flags=proto::kMcInWorld|(ground?proto::kMcOnGround:0);};
        int health=save.health;
        pose(950,false);wait([]{return false;},400);pose(300,false);wait([]{return false;},200);pose(0,true);
        bool broken=wait([&]{return read(webPtr,&web,sizeof(web)) && web.actionFunc!=original && web.timer>20;},2500);
        if(!broken){std::cerr<<"FAILED web impact: fall="<<player.fallDistance<<" ground="<<player.actor.bgCheckFlags<<" floorBg="<<player.actor.floorBgId<<" webBg="<<web.dyna.bgId<<" dynaFlags="<<int(web.dyna.interactFlags)<<" feet="<<player.actor.world.pos.y<<" web="<<web.dyna.actor.world.pos.y<<"\n";return 1;}
        if(save.health!=health){std::cerr<<"FAILED safe web landing damaged the player\n";return 1;}
        std::cout<<"PASS: actual Deku Tree floor web breaks from Steve's high jump and retains its safe-landing rule"<<std::endl;
    } else if(mode=="reflect") {
        Actor scrub{};bool found=false;
        actors([&](uintptr_t,Actor a){if(a.id==ACTOR_EN_DEKUNUTS || (a.id==ACTOR_EN_HINTNUTS && a.params!=10)){scrub=a;found=true;}});
        if(!found){std::cerr<<"FAILED no Deku scrub\n";return 1;}
        auto p=ToMinecraft({scrub.world.pos.x+120,scrub.world.pos.y,scrub.world.pos.z-120},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;mc.flags=proto::kMcInWorld|proto::kMcOnGround|proto::kMcShield|proto::kMcBlocking;
        bool reflected=wait([&]{
            bool reflected=false;
            actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_NUTSBALL){EnNutsball nut{};if(read(at,&nut,sizeof(nut)) && (nut.collider.base.atFlags&AT_TYPE_PLAYER) && !(nut.collider.base.atFlags&AT_TYPE_ENEMY)) reflected=true;}});
            return reflected;
        },18000);
        if(!reflected){std::cerr<<"FAILED native nut reflection: shield="<<int(player.currentShield)<<" flags="<<player.stateFlags1<<" player="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" scrub="<<scrub.world.pos.x<<","<<scrub.world.pos.y<<","<<scrub.world.pos.z<<"\n";return 1;}
        std::cout<<"PASS: an actual Deku scrub projectile ricochets into native player-owned damage under Minecraft shielding"<<std::endl;
    }
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
