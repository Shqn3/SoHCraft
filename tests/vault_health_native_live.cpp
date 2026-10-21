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
    bool visual=std::string(argv[4])=="visual",visualHold=false;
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
        if(!visual && (mc.flags&proto::kMcInWorld) && renderedEpoch!=sky.collisionEpoch) {
            struct {proto::RenTexture header;unsigned color;} texture{{1,1,1,0},0xFFFFFFFF};
            struct {proto::RenAvatar header;proto::RenBatch batch;proto::RenVertex vertices[3];} avatar{{1,3},{1,0,3,0},
                {{-.3f,0,0,0,0,0xFFFFFFFF,0xF0F,0},{.3f,0,0,1,0,0xFFFFFFFF,0xF0F,0},{0,1.8f,0,0.5f,1,0xFFFFFFFF,0xF0F,0}}};
            renderPacket(proto::kRenTexture,&texture,sizeof(texture));renderPacket(proto::kRenAvatar,&avatar,sizeof(avatar));
            renderedEpoch=sky.collisionEpoch;
        }
        if(followNative || (sky.flags&proto::kSkyNativePlayer)) {mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;}
        mc.teleportAck=visualHold?0:sky.teleportSeq;mc.healthSession=sky.healthSession;mc.healthRevision=sky.healthRevision;
        if(visual)mc.pitch=65;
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
    mc.flags=proto::kMcInWorld|proto::kMcOnGround|proto::kMcSneaking;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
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

    Point startFeet{player.actor.world.pos.x,player.actor.world.pos.y,player.actor.world.pos.z};
    auto position=[&](Point p){auto q=ToMinecraft(p,sky.worldId);mc.x=q.x;mc.y=q.y;mc.z=q.z;};
    int sx=int(std::floor(mc.x/16)),sy=int(std::floor(mc.y/16)),sz=int(std::floor(mc.z/16));
    float x=float(mc.x-sx*16),y=float(mc.y-sy*16),z=float(mc.z-sz*16);
    auto fixture=[&](float height,bool roof) {
        double angle=sky.yaw*3.141592653589793/180;
        float dx=float(-std::sin(angle)),dz=float(std::cos(angle));
        float x0=x-1,x1=x+1,z0=z-1,z1=z+1;
        if(std::abs(dz)>=std::abs(dx)) {
            if(dz>0){z0=z+0.3f;z1=z+3;}else{z0=z-3;z1=z-0.3f;}
        } else {
            if(dx>0){x0=x+0.3f;x1=x+3;}else{x0=x-3;x1=x-0.3f;}
        }
        proto::RenSolids section{sx,sy,sz,roof?2u:1u};
        proto::CollisionBox boxes[2]={{x0,y,z0,x1,y+height,z1},
                                    {x0,y+height+1.6f,z0,x1,y+height+1.7f,z1}};
        std::vector<unsigned char> bytes(16+section.count*24);
        std::memcpy(bytes.data(),&section,16);std::memcpy(bytes.data()+16,boxes,section.count*24);
        renderPacket(proto::kRenCollision,bytes.data(),unsigned(bytes.size()));
        position(startFeet);mc.flags=proto::kMcInWorld|proto::kMcOnGround|proto::kMcSneaking;
        wait([]{return false;},700);
        std::cout<<"fixture height="<<height*40<<" ledge="<<int(player.ledgeClimbType)<<" rise="<<player.yDistToLedge<<" wall="<<player.distToInteractWall<<" ground="<<player.actor.bgCheckFlags<<" yaw="<<sky.yaw<<std::endl;
    };
    auto request=[&]() {
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvNativeVault;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };
    fixture(2,false);
    mc.flags&=~proto::kMcSneaking;wait([]{return false;},150);request();
    bool crouch=wait([&]{return sky.flags&proto::kSkyVaulting;},400);
    if(crouch){std::cerr<<"FAIL standing initiated vault"<<std::endl;return 1;}
    std::cout<<"PASS standing rejects a reachable native vault"<<std::endl;
    mc.flags&=~proto::kMcSneaking;
    fixture(3,false);request();
    if(wait([&]{return sky.flags&proto::kSkyVaulting;},400)){std::cerr<<"FAIL vault exceeded age reach"<<std::endl;return 1;}
    std::cout<<"PASS native vault rejects ledge above Link's age reach"<<std::endl;
    fixture(2,true);request();
    if(wait([&]{return sky.flags&proto::kSkyVaulting;},400)){std::cerr<<"FAIL vault under blocked headroom"<<std::endl;return 1;}
    std::cout<<"PASS native vault rejects blocked landing headroom"<<std::endl;
    fixture(2,false);
    bool keyboard=std::string(argv[4])=="keyboard";
    if(keyboard)std::cout<<"READY: press Space in the isolated native game"<<std::endl;
    else request();
    if(!wait([&]{return sky.flags&proto::kSkyVaulting;},keyboard?300000:2000)){
        std::cerr<<"FAIL reachable vault did not start flags="<<sky.flags<<" action="<<reinterpret_cast<uintptr_t>(player.actionFunc)<<" ledge="<<int(player.ledgeClimbType)<<" rise="<<player.yDistToLedge<<" floor="<<player.actor.floorHeight<<std::endl;return 1;
    }
    if(keyboard)std::cout<<"PASS Space key begins native vault"<<std::endl;
    if(visual) {
        if(!wait([&]{return sky.posY>startFeet.y/40+0.5;},2000))return 1;
        visualHold=true;mc.flags|=proto::kMcScreenOpen;
        wait([]{return false;},200);
        std::cout<<"READY visual vault held mid-animation with missing avatar mesh and deliberately stale teleport acknowledgement"<<std::endl;
        if(!wait([&]{return std::filesystem::exists("work/vault-health-resume");},60000))return 1;
        visualHold=false;mc.flags&=~proto::kMcScreenOpen;
    }
    int samples=0;double previousY=sky.posY,maxGap=0;bool between=false,attached=true,mcView=true;
    bool complete=wait([&]{
        if(sky.flags&proto::kSkyVaulting){
            samples++;between|=sky.posY>startFeet.y/40+0.1&&sky.posY<startFeet.y/40+1.9;
            auto gapNow=[&]{auto feet=ToZelda({sky.posX,sky.posY,sky.posZ},sky.worldId);
                return std::hypot(std::hypot(feet.x-player.actor.world.pos.x,feet.z-player.actor.world.pos.z),feet.y-player.actor.world.pos.y);};
            double gap=gapNow();
            // Sky's seqlock and external process memory are separate snapshots.
            // Reobserve a discrepancy before treating a render-frame race as drift.
            for(int retry=0;gap>=0.6&&retry<4;++retry){
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                if(skyRead()&&snapshot())gap=std::min(gap,gapNow());
            }
            auto feet=ToZelda({sky.posX,sky.posY,sky.posZ},sky.worldId);
            if(gap>maxGap){maxGap=gap;if(gap>0.6)std::cout<<"attachment gap="<<gap<<" sky="<<feet.x<<","<<feet.y<<","<<feet.z<<" native="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<std::endl;}
            attached&=gap<0.6;
            mcView&=!(sky.flags&proto::kSkyNativeCamera);previousY=sky.posY;
            return false;
        }
        return !(sky.flags&(proto::kSkyNativePlayer|proto::kSkyLoading))&&player.actor.world.pos.y>startFeet.y+79;
    },5000);
    if(!complete||!between||samples<5||!attached||!mcView){
        std::cerr<<"FAIL vault motion complete="<<complete<<" intermediate="<<between<<" samples="<<samples<<" attached="<<attached<<" maxGap="<<maxGap<<" mcView="<<mcView<<" y="<<player.actor.world.pos.y<<" flags="<<sky.flags<<std::endl;return 1;
    }
    std::cout<<"PASS actual crouched native vault rises across a reachable ledge with intermediate poses, attached Link and Minecraft camera"<<std::endl;
    Point endFeet{player.actor.world.pos.x,player.actor.world.pos.y,player.actor.world.pos.z};
    position({endFeet.x+5,endFeet.y,endFeet.z+5});
    if(!wait([&]{return std::abs(player.actor.world.pos.x-endFeet.x-5)<0.1&&std::abs(player.actor.world.pos.z-endFeet.z-5)<0.1;},1000)){
        std::cerr<<"FAIL Minecraft control did not resume after vault"<<std::endl;return 1;
    }
    std::cout<<"PASS Minecraft movement resumes at the final vault position"<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
