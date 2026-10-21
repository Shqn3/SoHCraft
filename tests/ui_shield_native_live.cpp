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

    std::string mode=argv[4];
    auto event=[&](proto::McEvent event) {
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };
    if(mode=="inventory" || mode=="inventory-arrows") {
        proto::McEvent open{};open.type=proto::kEvNativeInventory;event(open);
        if(!wait([&]{return play.pauseCtx.state==6;},15000)){std::cerr<<"FAIL inventory did not open state="<<play.pauseCtx.state<<std::endl;return 1;}
        for(char key:{'S','D','W','A'}) {
            std::string label=mode=="inventory-arrows"?(key=='S'?"Down":key=='D'?"Right":key=='W'?"Up":"Left"):std::string(1,key);
            auto page=play.pauseCtx.pageIndex;int x=play.pauseCtx.cursorX[page],y=play.pauseCtx.cursorY[page];
            std::cout<<"READY inventory key "<<label<<" page="<<page<<" cursor="<<x<<","<<y<<std::endl;
            if(!wait([&]{return key=='S'?play.pauseCtx.cursorY[page]>y:key=='W'?play.pauseCtx.cursorY[page]<y:
                key=='D'?play.pauseCtx.cursorX[page]>x:play.pauseCtx.cursorX[page]<x;},180000)) {
                std::cerr<<"FAIL inventory key "<<key<<" cursor did not move in requested direction; input="<<int(play.state.input[0].rel.stick_x)<<","<<int(play.state.input[0].rel.stick_y)<<" pause axes="<<play.pauseCtx.stickRelX<<","<<play.pauseCtx.stickRelY<<std::endl;return 1;
            }
            std::cout<<"PASS inventory "<<label<<" moved actual pause cursor to "<<play.pauseCtx.cursorX[page]<<","<<play.pauseCtx.cursorY[page]<<std::endl;
            wait([]{return false;},1200);
        }
        if(mode=="inventory-arrows"){event(open);std::cout<<"READY close inventory through native inventory bridge event"<<std::endl;}
        else std::cout<<"READY close inventory with J"<<std::endl;
        if(!wait([&]{return play.pauseCtx.state==0;},60000)){std::cerr<<"FAIL inventory did not close\n";return 1;}
        if(!wait([&]{return !(sky.flags&(proto::kSkyLoading|proto::kSkyNativePlayer));},5000)){std::cerr<<"FAIL did not resume Minecraft\n";return 1;}
        std::cout<<"PASS "<<(mode=="inventory-arrows"?"native bridge event":"J")<<" closes inventory and resumes Minecraft control\n";
    } else if(mode=="gold" || mode=="gold-event") {
        Actor gold{};uintptr_t goldPtr=0;
        actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_SW&&(a.params&0xE000)&&a.colChkInfo.health&&!goldPtr){gold=a;goldPtr=at;}});
        if(!goldPtr){std::cerr<<"FAIL no Gold Skulltula in room\n";return 1;}
        auto p=ToMinecraft({gold.world.pos.x,gold.world.pos.y,gold.world.pos.z-100},sky.worldId);mc.x=p.x;mc.y=p.y;mc.z=p.z;
        unsigned target=0;
        if(!wait([&]{auto* table=reinterpret_cast<proto::ActorTable*>(base+proto::kOffActorTable);auto seq=table->seq;
            if(seq&1||table->count>proto::kMaxActors)return false;
            for(unsigned i=0;i<table->count;i++){auto a=table->actors[i];auto pos=ToZelda({a.x,a.y,a.z},sky.worldId);
                if((a.flags&proto::kActorAttackable)&&std::hypot(pos.x-gold.world.pos.x,pos.z-gold.world.pos.z)<40)target=a.formId;}
            MemoryBarrier();return seq==table->seq&&target;},5000)){std::cerr<<"FAIL skulltula damage target\n";return 1;}
        proto::McEvent hit{};hit.type=proto::kEvHitActor;hit.formId=target;hit.weapon=proto::kWeaponBlade;hit.a=8;event(hit);
        uintptr_t token=0;Actor pickup{};
        if(!wait([&]{actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_SI&&a.update){token=at;pickup=a;}});return token!=0;},10000)) {
            std::cerr<<"FAIL no native token\n";return 1;
        }
        wait([]{return false;},1000);read(token,&pickup,sizeof(pickup));
        p=ToMinecraft({pickup.world.pos.x,pickup.world.pos.y-10,pickup.world.pos.z},sky.worldId);mc.x=p.x;mc.y=p.y;mc.z=p.z;
        if(!wait([&]{
            if(play.msgCtx.msgLength>0)return true;
            if(read(token,&pickup,sizeof(pickup))&&pickup.update) {
                auto tokenFeet=ToMinecraft({pickup.world.pos.x,pickup.world.pos.y,pickup.world.pos.z},sky.worldId);
                mc.x=tokenFeet.x;mc.y=tokenFeet.y;mc.z=tokenFeet.z;
            }
            return false;
        },15000)){EnSi si{};read(token,&si,sizeof(si));std::cerr<<"FAIL token pickup did not open native text player="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" token="<<pickup.world.pos.x<<","<<pickup.world.pos.y<<","<<pickup.world.pos.z<<" flags="<<sky.flags<<" state="<<player.stateFlags1<<","<<player.stateFlags2<<" cs="<<int(player.csAction)<<","<<int(player.unk_6AD)<<" player cylinder="<<player.cylinder.dim.pos.x<<","<<player.cylinder.dim.pos.y<<","<<player.cylinder.dim.pos.z<<" height="<<player.cylinder.dim.height<<" shift="<<player.cylinder.dim.yShift<<" si flags="<<si.actor.flags<<" collider="<<si.collider.dim.pos.x<<","<<si.collider.dim.pos.y<<","<<si.collider.dim.pos.z<<" OC="<<int(si.collider.base.ocFlags1)<<","<<int(si.collider.base.ocFlags2)<<" count="<<play.colChkCtx.colOCCount<<std::endl;return 1;}
        std::cout<<"PASS actual Gold Skulltula dies, native token is collected and its popup opens"<<std::endl;
        if(!wait([&]{return play.msgCtx.msgMode==MSGMODE_TEXT_DONE;},15000)) {
            std::cerr<<"FAIL popup did not reach prompt mode="<<int(play.msgCtx.msgMode)<<std::endl;return 1;
        }
        std::cout<<"READY dismiss token popup mode="<<int(play.msgCtx.msgMode)<<" native flags="<<sky.flags<<" freeze="<<player.actor.freezeTimer<<std::endl;
        if(sky.flags&proto::kSkyEnemyMovement){std::cerr<<"FAIL dialogue freeze misclassified as enemy movement\n";return 1;}
        mc.flags|=proto::kMcShield|proto::kMcBlocking|proto::kMcScreenOpen;
        if(mode=="gold-event")interact();
        if(!wait([&]{return !play.msgCtx.msgLength&&play.msgCtx.msgMode==MSGMODE_NONE;},mode=="gold-event"?6000:60000)) {
            std::cerr<<"FAIL popup stuck mode="<<int(play.msgCtx.msgMode)<<" freeze="<<player.actor.freezeTimer<<std::endl;return 1;
        }
        mc.flags&=~(proto::kMcShield|proto::kMcBlocking|proto::kMcScreenOpen);
        if(!wait([&]{return !player.actor.freezeTimer&&!(sky.flags&proto::kSkyNativePlayer);},7000)) {
            std::cerr<<"FAIL token freeze/handoff did not release\n";return 1;
        }
        auto start=player.actor.world.pos;mc.x+=1;
        if(!wait([&]{return std::abs(player.actor.world.pos.x-start.x)>20;},3000)) {std::cerr<<"FAIL movement did not resume\n";return 1;}
        std::cout<<"PASS token popup dismisses, original freeze ends and Minecraft movement resumes"<<std::endl;
    } else if(mode=="shield") {
        int original=player.currentShield;
        mc.flags|=proto::kMcShield;wait([]{return false;},600);
        if(player.stateFlags1&PLAYER_STATE1_SHIELDING){std::cerr<<"FAIL shield active before Minecraft windup\n";return 1;}
        mc.flags|=proto::kMcBlocking;wait([]{return false;},700);
        for(double eye:{1.43,0.93,0.77}) {
            mc.eyeHeight=eye;mc.x+=0.3;wait([]{return false;},300);
            unsigned good=0,total=0;double maxError=0;
            auto until=Clock::now()+std::chrono::milliseconds(1200);
            while(Clock::now()<until) {
                pump();if(snapshot()) {
                    Point feet=ToZelda({mc.x,mc.y,mc.z},sky.worldId);auto expected=ShieldGeometry(feet,sky.yaw,eye);
                    auto matrix=ShieldReflectionMatrix(feet,sky.yaw,eye);double error=0;
                    for(int i=0;i<4;i++) {
                        auto v=player.shieldQuad.dim.quad[i];auto e=expected[i];
                        error=std::max(error,double(std::sqrt(std::pow(v.x-e.x,2)+std::pow(v.y-e.y,2)+std::pow(v.z-e.z,2))));
                    }
                    error=std::max(error,double(std::abs(player.shieldMf.xz-matrix.xz)*40));
                    error=std::max(error,double(std::abs(player.shieldMf.zz-matrix.zz)*40));
                    maxError=std::max(maxError,error);total++;
                    if(error<0.1&&(player.stateFlags1&PLAYER_STATE1_SHIELDING))good++;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            std::cout<<"Shield pose eye="<<eye<<" age="<<save.linkAge<<" yaw="<<sky.yaw<<" good="<<good<<"/"<<total<<" maxError="<<maxError<<std::endl;
            if(total<50||good<total*0.95){std::cerr<<"FAIL native draw overwrites Minecraft guard geometry/orientation\n";return 1;}
            std::cout<<"PASS actual drawn shield keeps Minecraft pose, full body coverage and reflection facing"<<std::endl;
        }
        mc.flags&=~proto::kMcBlocking;
        if(!wait([&]{return player.currentShield==original&&!(player.stateFlags1&PLAYER_STATE1_SHIELDING)&&!(player.shieldQuad.base.acFlags&AC_BOUNCED);},3000)) {
            std::cerr<<"FAIL released shield left equipment/state behind\n";return 1;
        }
        std::cout<<"PASS Minecraft block release restores native equipment and clears guard\n";
    } else if(mode=="reflect" || mode=="rear") {
        Actor scrub{};bool found=false;
        actors([&](uintptr_t,Actor a){if(a.id==ACTOR_EN_DEKUNUTS||(a.id==ACTOR_EN_HINTNUTS&&a.params!=10)){scrub=a;found=true;}});
        if(!found){std::cerr<<"FAIL no Deku scrub\n";return 1;}
        double facing=-sky.yaw*3.141592653589793/180.0,side=mode=="rear"?1:-1;
        auto p=ToMinecraft({scrub.world.pos.x+side*170*std::sin(facing),scrub.world.pos.y,
            scrub.world.pos.z+side*170*std::cos(facing)},sky.worldId);
        mc.x=p.x;mc.y=p.y;mc.z=p.z;mc.eyeHeight=save.linkAge?0.93:1.43;mc.flags|=proto::kMcShield|proto::kMcBlocking;
        int health=save.health;bool bounced=false,returned=false;unsigned nuts=0;
        auto observe=[&]{actors([&](uintptr_t at,Actor a){if(a.id==ACTOR_EN_NUTSBALL){nuts++;EnNutsball nut{};
            if(read(at,&nut,sizeof(nut))&&(nut.collider.base.atFlags&AT_TYPE_PLAYER)&&!(nut.collider.base.atFlags&AT_TYPE_ENEMY)) {
                bounced=true;double angle=nut.actor.world.rot.y*3.141592653589793/32768;
                auto here=player.actor.world.pos;double dx=scrub.world.pos.x-here.x,dz=scrub.world.pos.z-here.z;
                returned=(dx*std::sin(angle)+dz*std::cos(angle))/std::hypot(dx,dz)>0.98;
            }}});return mode=="rear"?save.health<health:bounced;};
        if(!wait(observe,25000)){std::cerr<<"FAIL projectile path mode="<<mode<<" age="<<save.linkAge<<" yaw="<<sky.yaw<<" nuts="<<nuts<<" shield="<<int(player.currentShield)<<" health="<<save.health<<" initial="<<health<<std::endl;return 1;}
        if(mode=="rear") {
            if(bounced){std::cerr<<"FAIL rear attack was blocked\n";return 1;}
            std::cout<<"PASS actual rear Deku projectile damages Steve through held guard\n";
        } else {
            if(!returned||save.health!=health){std::cerr<<"FAIL ricochet direction or shield took damage\n";return 1;}
            std::cout<<"PASS actual frontal Deku projectile reflects toward shooter without damage at age "<<save.linkAge<<std::endl;
        }
    } else return 9;
    header->mcPid=0;header->mcHeartbeatMs=0;
    std::cout<<"PASS DONE "<<mode<<std::endl;return 0;
}
