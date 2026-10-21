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
    std::string mode=argv[4];
    if(mode=="inspect") {
        actors([&](uintptr_t,Actor a){std::cout<<"Actor "<<std::hex<<a.id<<std::dec<<" category="<<int(a.category)<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" params="<<a.params<<std::endl;});
        CollisionHeader ch{};read(reinterpret_cast<uintptr_t>(play.colCtx.colHeader),&ch,sizeof(ch));
        for(int i=0;i<ch.numPolygons;++i) {
            CollisionPoly poly{};SurfaceType type{};read(reinterpret_cast<uintptr_t>(ch.polyList)+i*sizeof(poly),&poly,sizeof(poly));
            read(reinterpret_cast<uintptr_t>(ch.surfaceTypeList)+poly.type*sizeof(type),&type,sizeof(type));
            if(((type.data[0]>>21)&31)!=5)continue;
            Vec3s v[3];for(int k=0;k<3;++k)read(reinterpret_cast<uintptr_t>(ch.vtxList)+COLPOLY_VTX_INDEX(poly.vtxData[k])*sizeof(Vec3s),&v[k],sizeof(v[k]));
            double x=(std::min({v[0].x,v[1].x,v[2].x})+std::max({v[0].x,v[1].x,v[2].x}))/2.0;
            double z=(std::min({v[0].z,v[1].z,v[2].z})+std::max({v[0].z,v[1].z,v[2].z}))/2.0;
            std::cout<<"Crawl entrance center="<<x<<","<<std::min({v[0].y,v[1].y,v[2].y})<<","<<z<<" normal="<<poly.normal.x<<","<<poly.normal.z<<std::endl;
        }
    } else if(mode=="gold") {
        Actor gold{};uintptr_t goldPtr=0;
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_SW && (a.params&0xE000) && a.colChkInfo.health && !goldPtr){gold=a;goldPtr=at;}});
        if(!goldPtr){std::cerr<<"FAILED no Gold Skulltula in test room\n";return 1;}
        auto p=ToMinecraft({gold.world.pos.x,gold.world.pos.y,gold.world.pos.z-100},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;
        unsigned target=0;
        bool exported=wait([&]{
            auto* table=reinterpret_cast<proto::ActorTable*>(base+proto::kOffActorTable);
            auto seq=table->seq;if(seq&1 || table->count>proto::kMaxActors)return false;
            for(unsigned i=0;i<table->count;++i) {auto a=table->actors[i];auto pos=ToZelda({a.x,a.y,a.z},sky.worldId);
                if((a.flags&proto::kActorAttackable) && std::hypot(pos.x-gold.world.pos.x,pos.z-gold.world.pos.z)<40)target=a.formId;
            }
            MemoryBarrier();return seq==table->seq && target;
        },4000);
        if(!exported){std::cerr<<"FAILED Gold Skulltula not exported as damage target\n";return 1;}
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto h=InterlockedCompareExchange64(head,0,0);
        proto::McEvent hit{};hit.type=proto::kEvHitActor;hit.formId=target;hit.weapon=proto::kWeaponBlade;hit.a=8;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(hit),&hit,sizeof(hit));InterlockedExchange64(head,h+1);
        if(!wait([&]{return read(goldPtr,&gold,sizeof(gold)) && !gold.colChkInfo.health;},4000)) {std::cerr<<"FAILED Gold Skulltula health="<<int(gold.colChkInfo.health)<<" category="<<int(gold.category)<<"\n";return 1;}
        bool token=wait([&]{bool token=false;actors([&](uintptr_t,Actor a){if(a.id==ACTOR_EN_SI && a.update)token=true;});return token;},8000);
        if(!token){std::cerr<<"FAILED native Gold Skulltula token did not spawn\n";return 1;}
        std::cout<<"PASS: actual NPC-category Gold Skulltula exports a Minecraft hit target, dies from Steve's sword hit and drops its native token"<<std::endl;
    } else if(mode=="crawl") {
        auto entry=ToMinecraft({-902,-820,0},sky.worldId); mc.x=entry.x;mc.y=entry.y;mc.z=entry.z;

        if(!wait([&]{return player.stateFlags2&PLAYER_STATE2_DO_ACTION_ENTER;},4000)) {
            std::cerr<<"FAILED crawl prompt: pos="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" yaw="<<player.actor.shape.rot.y<<" bgFlags="<<player.actor.bgCheckFlags<<" wall="<<player.actor.wallYaw<<" flags="<<player.stateFlags2<<" dist="<<player.distToInteractWall<<" ledge="<<player.yDistToLedge<<"\n";return 1;
        }
        interact();
        if(!wait([&]{return player.stateFlags2&PLAYER_STATE2_CRAWLING;},3500)) {std::cerr<<"FAILED entering crawlspace\n";return 1;}
        std::cout<<"READY: native crawl active; press W to traverse"<<std::endl;
        auto begin=player.actor.world.pos;bool moved=false;
        bool exited=wait([&]{
            if(std::hypot(player.actor.world.pos.x-begin.x,player.actor.world.pos.z-begin.z)>35)moved=true;
            return moved && !(player.stateFlags2&PLAYER_STATE2_CRAWLING) && !(sky.flags&proto::kSkyNativePlayer);
        },300000);
        if(!exited){std::cerr<<"FAILED crawl exit: moved="<<moved<<" pos="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" flags="<<player.stateFlags2<<" dist="<<player.distToInteractWall<<" ledge="<<player.yDistToLedge<<"\n";return 1;}
        std::cout<<"PASS: Steve enters the actual Zelda crawlspace, moves under native collision and exits back into Minecraft control"<<std::endl;
    } else if(mode=="push" || mode=="grab") {
        Actor block{};uintptr_t blockPtr=0;
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_OBJ_OSHIHIKI && a.update && !blockPtr){block=a;blockPtr=at;}});
        if(!blockPtr){std::cerr<<"FAILED no native push block\n";return 1;}
        double half=0;
        for(auto& bg:play.colCtx.dyna.bgActors) if(reinterpret_cast<uintptr_t>(bg.actor)==blockPtr) {
            CollisionHeader ch{};if(read(reinterpret_cast<uintptr_t>(bg.colHeader),&ch,sizeof(ch))) half=std::max(std::abs(int(ch.minBounds.z)),std::abs(int(ch.maxBounds.z)))*block.scale.z;
        }
        if(!half){std::cerr<<"FAILED push block has no native collision header\n";return 1;}
        auto p=ToMinecraft({block.world.pos.x-half-12,block.world.pos.y,block.world.pos.z},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;
        if(!wait([&]{return player.stateFlags2&PLAYER_STATE2_DO_ACTION_GRAB;},4000)) {std::cerr<<"FAILED grab prompt block="<<block.world.pos.x<<","<<block.world.pos.y<<","<<block.world.pos.z<<" scale="<<block.scale.x<<" playerZ="<<player.actor.world.pos.z<<" bg="<<player.actor.bgCheckFlags<<"\n";return 1;}
        interact();
        if(!wait([&]{return player.stateFlags2&PLAYER_STATE2_GRABBING_DYNAPOLY;},3500)){std::cerr<<"FAILED grabbing native object\n";return 1;}
        if(mode=="grab") {
            if(!wait([&]{return player.stateFlags2&PLAYER_STATE2_GRABBING_DYNAPOLY;},2500))return 1;
            interact();
            if(!wait([&]{return !(player.stateFlags2&(PLAYER_STATE2_GRABBING_DYNAPOLY|PLAYER_STATE2_MOVING_DYNAPOLY)) && !(sky.flags&proto::kSkyNativePlayer);},12000)){std::cerr<<"FAILED grab release\n";return 1;}
            std::cout<<"PASS: Steve grabs an actual Zelda push block, holds it through native control and releases back into Minecraft control"<<std::endl;
            header->mcPid=0;header->mcHeartbeatMs=0;return 0;
        }
        auto begin=block.world.pos;
        std::cout<<"READY: native object grabbed; press W to push"<<std::endl;
        if(!wait([&]{return read(blockPtr,&block,sizeof(block)) && std::hypot(block.world.pos.x-begin.x,block.world.pos.z-begin.z)>20;},90000)) {std::cerr<<"FAILED object did not move\n";return 1;}
        interact();
        if(!wait([&]{return !(player.stateFlags2&(PLAYER_STATE2_GRABBING_DYNAPOLY|PLAYER_STATE2_MOVING_DYNAPOLY)) && !(sky.flags&proto::kSkyNativePlayer);},12000)){std::cerr<<"FAILED grab release\n";return 1;}
        std::cout<<"PASS: Steve grabs an actual Zelda push block, moves it with W, releases with G and returns to Minecraft control"<<std::endl;
    }
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
