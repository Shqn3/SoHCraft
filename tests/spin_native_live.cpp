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
#include "SwordCombat.h"
#include "src/overlays/actors/ovl_Boss_Ganon/z_boss_ganon.h"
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
    proto::SkyState sky{};proto::McState mc{};bool followNative=false;bool duelActive=false;Point duelFeet{0,0,420};unsigned renderedEpoch=~0u;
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
        if(duelActive && !(sky.flags&proto::kSkyNativePlayer)){auto arena=ToMinecraft(duelFeet,sky.worldId);mc.x=arena.x;mc.y=arena.y;mc.z=arena.z;mc.yaw=180;}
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


    auto BossGanon_HitByLightBallAddr=address("142c0dc70");
    auto BossGanon_VulnerableAddr=address("142c0e620");
    bool wantBig=std::string(argv[4])=="ganon-big";
    auto event=[&](unsigned type,unsigned formId,unsigned flags,unsigned weapon=ITEM_SWORD_MASTER,float damage=8) {
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent ev{};ev.type=type;ev.formId=formId;ev.flags=flags;ev.weapon=weapon;ev.a=damage;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(ev),&ev,sizeof(ev));InterlockedExchange64(head,h+1);
    };
    auto ack=[&](unsigned token) {
        auto* ring=base+proto::kOffInputRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);int result=-1;
        while(t<h){proto::InputEvent ev{};std::memcpy(&ev,ring+proto::kInputRingDataOff+(t%proto::kInputRingEntries)*sizeof(ev),sizeof(ev));
            if(ev.type==proto::kInSpinResult&&ev.code==token)result=ev.a;++t;}
        InterlockedExchange64(tail,t);return result;
    };
    auto actionAt=Clock::now();
    if(!wait([&]{if(play.msgCtx.msgMode && Clock::now()>actionAt){interact();actionAt=Clock::now()+std::chrono::milliseconds(600);}
        return !(sky.flags&(proto::kSkyNativePlayer|proto::kSkyLoading|proto::kSkyMenuOpen));},60000)){std::cerr<<"FAIL native control unavailable\n";return 1;}
    duelActive=true;wait([]{return false;},1000);
    if(!wantBig){
    event(proto::kEvZeldaItem,ITEM_BOW,1);wait([]{return false;},250);
    if(!wait([&]{return save.magicState==MAGIC_STATE_IDLE && save.magic>=4;},10000)){std::cerr<<"FAIL debug magic fill did not settle\n";return 1;}
    int magicBefore=save.magic;event(proto::kEvZeldaSpin,101,3);
    int result=-1;if(!wait([&]{result=ack(101);return result>=0;},3000)||result!=0||save.magic!=magicBefore){std::cerr<<"FAIL wrong selected sword result="<<result<<" magic="<<int(save.magic)<<" before="<<magicBefore<<" sky="<<sky.flags<<" native="<<player.csAction<<" msg="<<int(play.msgCtx.msgMode)<<std::endl;return 1;}
    std::cout<<"PASS native spin rejects wrong selected weapon without spending magic\n";
    event(proto::kEvZeldaItem,ITEM_SWORD_MASTER,1);wait([]{return false;},300);
    event(proto::kEvZeldaSpin,102,3);result=-1;
    if(!wait([&]{result=ack(102);return result>=0;},3000)||result!=3){std::cerr<<"FAIL charged spin acknowledgement="<<result<<" magic="<<int(save.magic)<<std::endl;return 1;}
    if(!wait([&]{return save.magic==magicBefore-2;},3000)){std::cerr<<"FAIL spin magic cost="<<int(save.magic)<<std::endl;return 1;}
    std::cout<<"PASS native strong spin approves original sword, spends two magic and retains Minecraft control\n";
    if(!wait([&]{return save.magicState==MAGIC_STATE_IDLE;},3000)){std::cerr<<"FAIL spin leaves native magic busy\n";return 1;}
    event(proto::kEvZeldaSpin,103,3);result=-1;
    if(!wait([&]{result=ack(103);return result>=0;},3000)||result!=3||!wait([&]{return save.magic==magicBefore-4&&save.magicState==MAGIC_STATE_IDLE;},3000)){
        std::cerr<<"FAIL repeated charged spin result="<<result<<" magic="<<int(save.magic)<<" state="<<save.magicState<<std::endl;return 1;}
    std::cout<<"PASS repeated native charged spin spends exactly two more magic and restores meter idle\n";
    mc.flags|=proto::kMcBlocking;wait([]{return false;},100);event(proto::kEvZeldaSpin,104,3);result=-1;
    if(!wait([&]{result=ack(104);return result>=0;},3000)||result!=0||save.magic!=magicBefore-4){std::cerr<<"FAIL blocking spin was accepted\n";return 1;}
    mc.flags&=~proto::kMcBlocking;
    std::cout<<"PASS native shield blocking rejects spin without magic cost\n";
    }else{event(proto::kEvZeldaItem,ITEM_SWORD_MASTER,1);wait([]{return false;},500);}
    auto arena=ToMinecraft({0,0,350},sky.worldId);mc.x=arena.x;mc.y=arena.y;mc.z=arena.z;mc.yaw=180;wait([]{return false;},500);
    unsigned ordinary=0,spins=0,big=0;uintptr_t watched=0;BossGanon beforeOrb{},orb{},boss{};bool submitted=false,spin=false;auto shotAt=Clock::now();
    auto bossHitAt=Clock::now();
    auto until=Clock::now()+std::chrono::seconds(wantBig?220:110);auto traceAt=Clock::now();
    while(Clock::now()<until && (wantBig?big<2:ordinary+spins<5)) {
        pump();if(!snapshot())continue;
        if(wantBig)actors([&](uintptr_t at,Actor a){if(a.id!=ACTOR_BOSS_GANON||a.params!=-1)return;BossGanon b{};if(!read(at,&b,sizeof(b)))return;
            auto function=reinterpret_cast<uintptr_t>(b.actionFunc);unsigned form=0;auto* table=reinterpret_cast<proto::ActorTable*>(base+proto::kOffActorTable);
            for(unsigned i=0;i<std::min(table->count,proto::kMaxActors);++i){auto& r=table->actors[i];auto p=ToZelda({r.x,r.y,r.z},sky.worldId);if(std::hypot(p.x-b.unk_1FC.x,p.z-b.unk_1FC.z)<40)form=r.formId;}
            if(b.actor.colChkInfo.health>=20 && function==BossGanon_HitByLightBallAddr && form && Clock::now()>bossHitAt){
                event(proto::kEvHitActor,form,proto::kHitZelda|proto::kHitProjectile,ITEM_ARROW_LIGHT);bossHitAt=Clock::now()+std::chrono::milliseconds(300);}
            if(b.actor.colChkInfo.health>=20 && function==BossGanon_VulnerableAddr && b.unk_1C2>=3 && form){
                duelFeet={b.unk_1FC.x,0,b.unk_1FC.z+60};if(Clock::now()>bossHitAt){event(proto::kEvZeldaSpin,300+ordinary+spins,3);bossHitAt=Clock::now()+std::chrono::milliseconds(800);}}
            else duelFeet={0,0,420};
        });
        bool trace=Clock::now()>traceAt;if(trace){traceAt=Clock::now()+std::chrono::seconds(5);std::cout<<"TRACE Steve="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" sky="<<sky.flags<<std::endl;
            actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_BOSS_GANON){BossGanon o{};if(read(at,&o,sizeof(o)))std::cout<<"TRACE boss param="<<a.params<<" state="<<o.unk_1C2<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" health="<<unsigned(a.colChkInfo.health)<<" action="<<reinterpret_cast<uintptr_t>(o.actionFunc)<<" ac="<<unsigned(o.collider.base.acFlags)<<std::endl;}});}
        if(submitted) {
            if(Clock::now()-shotAt<std::chrono::seconds(2)&&read(watched,&orb,sizeof(orb))&&orb.actor.update&&orb.actor.id==ACTOR_BOSS_GANON&&orb.actor.params==beforeOrb.actor.params&&orb.actor.parent==beforeOrb.actor.parent) {
                if((orb.actor.params<0xC8&&orb.unk_1C2!=0)||(orb.actor.params>=0x104&&orb.unk_1C2==12)) {
                    if(!read(reinterpret_cast<uintptr_t>(orb.actor.parent),&boss,sizeof(boss)))return 1;
                    if(orb.actor.params<0xC8){
                        // Heading was computed after the update's one movement step.
                        Point origin{beforeOrb.actor.world.pos.x+beforeOrb.actor.velocity.x,beforeOrb.actor.world.pos.y+beforeOrb.actor.velocity.y,beforeOrb.actor.world.pos.z+beforeOrb.actor.velocity.z};
                        auto wanted=OrbAim(origin,{boss.unk_1FC.x,boss.unk_1FC.y,boss.unk_1FC.z});
                        if(std::abs(s16(wanted.y-orb.actor.world.rot.y))>1200||std::abs(s16(wanted.x-orb.actor.world.rot.x))>1200){std::cerr<<"FAIL returned orb aimed away from boss\n";return 1;}
                        if(spin&&orb.actor.speedXZ<19){std::cerr<<"FAIL spin lacked native volley speed\n";return 1;}
                    } else {if(std::hypot(orb.unk_1F0.x-boss.unk_1FC.x,orb.unk_1F0.z-boss.unk_1FC.z)>8){std::cerr<<"FAIL large volley selected random target\n";return 1;}++big;}
                    if(spin)++spins;else ++ordinary;
                    std::cout<<"PASS real Ganondorf "<<(orb.actor.params<0xC8?"tennis orb":"large volley")<<" aimed at boss after "<<(spin?"spin":"sword")<<" hit; count="<<ordinary+spins<<std::endl;
                    submitted=false;watched=0;
                } else if(orb.unk_1A8){submitted=false;watched=0;}
            }else{submitted=false;watched=0;}
        } else {
            actors([&](uintptr_t at,Actor a){
                if(submitted||a.id!=ACTOR_BOSS_GANON||a.params<0x64||(a.params>=0xC8&&a.params<0x104)||!a.parent)return;
                BossGanon candidate{};if(!read(at,&candidate,sizeof(candidate))||candidate.unk_1A8||candidate.timers[1]||
                    (a.params<0xC8?candidate.unk_1C2!=0:candidate.unk_1C2!=11))return;
                double distance=std::hypot(a.world.pos.x-player.actor.world.pos.x,a.world.pos.z-player.actor.world.pos.z);
                if(distance>90||std::abs(a.world.pos.y-player.actor.world.pos.y-40)>45)return;
                unsigned form=0;double formDistance=70;auto* table=reinterpret_cast<proto::ActorTable*>(base+proto::kOffActorTable);
                for(unsigned i=0;i<std::min(table->count,proto::kMaxActors);++i){auto& record=table->actors[i];auto p=ToZelda({record.x,record.y,record.z},sky.worldId);
                    double d=std::hypot(p.x-candidate.collider.dim.pos.x,p.z-candidate.collider.dim.pos.z);
                    if(d<formDistance&&std::abs(p.y-candidate.collider.dim.pos.y-candidate.collider.dim.yShift)<30){form=record.formId;formDistance=d;}}
                if(!form)return;
                spin=(wantBig && a.params>=0x104)?big==1:ordinary>=2 && spins<2;
                event(spin?proto::kEvZeldaSpin:proto::kEvHitActor,spin?200+spins:form,spin?3:proto::kHitZelda);
                watched=at;beforeOrb=candidate;submitted=true;shotAt=Clock::now();if(wantBig && a.params>=0x104)std::cout<<"TRACE volley attack param="<<a.params<<" form="<<form<<" spin="<<spin<<" table distance="<<formDistance<<std::endl;
            });
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if(wantBig?big<2:ordinary<2||spins<1){std::cerr<<"FAIL insufficient actual orb returns: sword="<<ordinary<<" spin="<<spins<<std::endl;return 1;}
    std::cout<<"PASS DONE real Ganondorf returns ordinary="<<ordinary<<" spin="<<spins<<" big="<<big<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
