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
    if(std::string(argv[4])=="14") {

    unsigned id=14;
    if(!wait([&]{return !(sky.flags&(proto::kSkyNativePlayer|proto::kSkyMenuOpen|proto::kSkyLoading))&&player.csAction==0;},15000)){std::cerr<<"FAIL entrance cutscene"<<std::endl;return 9;}
    auto actorOf=[&]{uintptr_t result=0;actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_BOOM&&a.update)result=at;});return result;};
    auto click=[&]{mc.flags|=proto::kMcZeldaUse;item(id,2);};
    auto release=[&]{mc.flags&=~proto::kMcZeldaUse;item(id,8);};
    auto aimed=[&]{return player.unk_6AD!=0 || player.focusActor || (player.stateFlags1&(PLAYER_STATE1_PARALLEL|PLAYER_STATE1_HOSTILE_LOCK_ON|PLAYER_STATE1_FRIENDLY_ACTOR_FOCUS)) || (sky.flags&(proto::kSkyNativeCamera|proto::kSkyNativePlayer));};
    item(id,1);wait([]{return false;},150);auto pressed=Clock::now();click();
    if(!wait([&]{return actorOf()!=0;},1000)){std::cerr<<"FAIL no original boomerang on press"<<std::endl;return 10;}
    auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-pressed).count();
    EnBoom b{};auto projectile=actorOf();read(projectile,&b,sizeof(b));
    if(ms>250 || b.moveTo || aimed()){std::cerr<<"FAIL delayed/targeted throw ms="<<ms<<" target="<<b.moveTo<<" flags="<<std::hex<<player.stateFlags1<<std::endl;return 11;}
    std::cout<<"PASS original boomerang launches on click without aim, targeting or throw delay; ms="<<ms<<std::endl;
    item(id,2);
    unsigned maxTimer=unsigned(b.returnTimer);bool returnTarget=false,badAim=false;double distance=0;
    auto start=player.actor.world.pos;
    bool caught=wait([&]{read(projectile,&b,sizeof(b));maxTimer=std::max(maxTimer,unsigned(b.returnTimer));returnTarget|=b.moveTo==reinterpret_cast<Actor*>(playerPtr);badAim|=aimed();distance=std::max(distance,double(std::hypot(b.actor.world.pos.x-start.x,b.actor.world.pos.z-start.z)));return !actorOf();},10000);
    std::cout<<"original boom timer="<<maxTimer<<" distance="<<distance<<" returnTarget="<<returnTarget<<" caught="<<caught<<std::endl;
    if(!caught||!returnTarget||maxTimer<18||badAim){std::cerr<<"FAIL native flight/return or native target mode"<<std::endl;return 12;}
    std::cout<<"PASS original boomerang range and return/catch retain Steve control throughout"<<std::endl;
    if(wait([&]{return actorOf()!=0;},1000)){std::cerr<<"FAIL repeated held/busy shot"<<std::endl;return 13;}
    release();if(wait([&]{return actorOf()!=0;},500)){std::cerr<<"FAIL shot on release"<<std::endl;return 14;}
    float beforeX=player.actor.world.pos.x;mc.x+=.5;
    if(!wait([&]{return player.actor.world.pos.x>beforeX+10;},2000)||aimed()){std::cerr<<"FAIL Steve movement after return"<<std::endl;return 15;}
    click();release();if(!wait([&]{return actorOf()!=0;},500)||!wait([&]{return !actorOf();},10000)){std::cerr<<"FAIL quick tap"<<std::endl;return 16;}
    std::cout<<"PASS held debounce, busy rejection, release idle, quick tap and movement after catch"<<std::endl;
    int sx=int(std::floor(mc.x/16)),sy=int(std::floor(mc.y/16)),sz=int(std::floor(mc.z/16));
    float x=float(mc.x-sx*16),y=float(mc.y-sy*16),z=float(mc.z-sz*16);
    struct {proto::RenSolids section;proto::CollisionBox box;} solids{{sx,sy,sz,1},{x-1,y+0.4f,z-3.3f,x+1,y+3,z-3}};
    renderPacket(proto::kRenCollision,&solids,sizeof(solids));wait([]{return false;},750);click();release();
    if(!wait([&]{return actorOf()!=0;},500)){std::cerr<<"FAIL block shot"<<std::endl;return 17;}
    projectile=actorOf();
    if(!wait([&]{return read(projectile,&b,sizeof(b))&&b.returnTimer==0&&b.moveTo==reinterpret_cast<Actor*>(playerPtr)&&actorOf();},3000)
       || !wait([&]{return !actorOf();},5000)){std::cerr<<"FAIL native block bounce/return"<<std::endl;return 18;}
    std::cout<<"PASS original boomerang bounces and returns on actual placed-block geometry"<<std::endl;
    std::cout<<"DONE native tool 14"<<std::endl;header->mcPid=0;header->mcHeartbeatMs=0;return 0;
    } else {

    unsigned id=std::stoul(argv[4]);
    if(!wait([&]{return !(sky.flags&(proto::kSkyNativePlayer|proto::kSkyMenuOpen|proto::kSkyLoading))&&player.csAction==0;},15000)){std::cerr<<"FAIL entrance cutscene did not finish"<<std::endl;return 9;}
    uintptr_t stats[4]{};std::stringstream values(argv[5]);std::string value;
    for(auto& at:stats){std::getline(values,value,',');at=std::stoull(value,nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);}
    unsigned hiddenBefore=0,visibleBefore=0;read(stats[0],&hiddenBefore,4);read(stats[1],&visibleBefore,4);
    bool handSeen=false;
    auto actorOf=[&](int kind){uintptr_t result=0;actors([&](uintptr_t at,Actor a){if(a.id==kind&&a.update)result=at;});return result;};
    auto inFlight=[&]{ArmsHook h{};auto at=actorOf(ACTOR_ARMS_HOOK);return at&&read(at,&h,sizeof(h))&&h.timer>0;};
    auto caught=[&]{ArmsHook h{};auto at=actorOf(ACTOR_ARMS_HOOK);return at&&read(at,&h,sizeof(h))&&h.timer==0&&player.heldActor==reinterpret_cast<Actor*>(at);};
    auto click=[&]{mc.flags|=proto::kMcZeldaUse;item(id,2);};
    auto release=[&]{mc.flags&=~proto::kMcZeldaUse;item(id,8);};
    auto settle=[&]{return caught()&&!player.actor.parent&&!(player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT)&&!(sky.flags&proto::kSkyNativePlayer)&&player.unk_6AD==0;};
    auto move=[&]{float before=player.actor.world.pos.x;mc.x+=.5;return wait([&]{return player.actor.world.pos.x>before+10&&!(sky.flags&proto::kSkyNativePlayer);},2000);};
    item(id,1);wait([]{return false;},150);click();
    if(!wait(inFlight,8000)){std::cerr<<"FAIL click did not fire held="<<int(player.heldItemAction)<<" aim="<<int(player.unk_6AD)<<std::endl;return 10;}
    if(player.unk_6AD==2 || (sky.flags&proto::kSkyNativeCamera)){std::cerr<<"FAIL click entered native aim/camera"<<std::endl;return 11;}
    std::cout<<"PASS right-click fires original hook actor while mouse remains held, without native aim"<<std::endl;
    unsigned maxTimer=0;bool badCamera=false,aimed=false;
    item(id,2); // Busy second press must not queue another shot.
    bool returned=wait([&]{ArmsHook h{};read(actorOf(ACTOR_ARMS_HOOK),&h,sizeof(h));maxTimer=std::max(maxTimer,unsigned(h.timer));
        unsigned visible=0;Vec3f anchor{};read(stats[1],&visible,4);read(stats[2],&anchor,sizeof(anchor));
        if(visible>visibleBefore)handSeen|=anchor.y<player.unk_3C8.y-10 && std::abs(anchor.x-player.unk_3C8.x)>8;badCamera|=bool(sky.flags&proto::kSkyNativeCamera);aimed|=player.unk_6AD==2;return caught();},10000);
    std::cout<<"original timer="<<maxTimer<<" caught="<<returned<<std::endl;
    if(!returned||badCamera||aimed||maxTimer<(id==11?23:10)){std::cerr<<"FAIL original flight/return/timer"<<std::endl;return 12;}
    if(wait(inFlight,1500)){std::cerr<<"FAIL repeated shot while held or busy click queued"<<std::endl;return 13;}
    unsigned visibleCaught=0,hiddenCaught=0,visibleLater=0,hiddenLater=0;
    read(stats[1],&visibleCaught,4);read(stats[0],&hiddenCaught,4);wait([]{return false;},500);
    read(stats[1],&visibleLater,4);read(stats[0],&hiddenLater,4);
    if(!handSeen||visibleCaught<=visibleBefore||visibleLater!=visibleCaught||hiddenLater<=hiddenCaught){std::cerr<<"FAIL native idle/flight draw decisions hand="<<handSeen<<" visible="<<visibleBefore<<","<<visibleCaught<<","<<visibleLater<<" hidden="<<hiddenCaught<<","<<hiddenLater<<std::endl;return 20;}
    std::cout<<"PASS actual native draw omits caught tip/chain and uses a below/right hand tether in flight"<<std::endl;
    release();if(wait(inFlight,500)){std::cerr<<"FAIL shot on release"<<std::endl;return 14;}
    if(!wait(settle,2000)||!move()){std::cerr<<"FAIL movement frozen after catch aim="<<int(player.unk_6AD)<<" flags="<<std::hex<<player.stateFlags1<<","<<player.stateFlags3<<" sky="<<sky.flags<<std::endl;return 15;}
    std::cout<<"PASS one shot per press, busy clicks ignored, release idle and Steve moves after catch"<<std::endl;
    click();release(); // Deliberately release before the next native frame.
    if(!wait(inFlight,3000)||!wait(caught,10000)||!wait(settle,3000)){std::cerr<<"FAIL quick second tap or return"<<std::endl;return 16;}
    std::cout<<"PASS a quick subsequent tap fires without holding or native aim"<<std::endl;
    int sx=int(std::floor(mc.x/16)),sy=int(std::floor(mc.y/16)),sz=int(std::floor(mc.z/16));
    float x=float(mc.x-sx*16),y=float(mc.y-sy*16),z=float(mc.z-sz*16);
    struct {proto::RenSolids section;proto::CollisionBox box;} solids{{sx,sy,sz,1},{x-1,y+0.4f,z-3.3f,x+1,y+3,z-3}};
    renderPacket(proto::kRenCollision,&solids,sizeof(solids));wait([]{return false;},750);
    auto before=player.actor.world.pos;click();release();
    if(!wait([&]{return player.actor.parent || (player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT);},5000)
       || !wait([&]{return std::hypot(player.actor.world.pos.x-before.x,player.actor.world.pos.z-before.z)>30;},3000)){
        std::cerr<<"FAIL native hookable surface latch/pull"<<std::endl;return 17;
    }
    if(sky.flags&proto::kSkyNativeCamera){std::cerr<<"FAIL native camera during pull"<<std::endl;return 18;}
    std::cout<<"PASS click latches real placed-block geometry and pulls Steve with original Zelda movement"<<std::endl;
    if(!wait(settle,10000)||!move()){std::cerr<<"FAIL frozen after pull aim="<<int(player.unk_6AD)<<" flags="<<std::hex<<player.stateFlags1<<","<<player.stateFlags3<<" sky="<<sky.flags<<std::endl;return 19;}
    std::cout<<"PASS original grapple/catch releases Steve movement after the pull"<<std::endl;
    std::cout<<"DONE native tool "<<id<<std::endl;header->mcPid=0;header->mcHeartbeatMs=0;return 0;
    }
}
