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
#include "src/overlays/actors/ovl_Obj_Syokudai/z_obj_syokudai.h"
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
        mc.health=sky.health;mc.maxHealth=sky.maxHealth;mc.eyeHeight=0.99;mc.fovDeg=70;mc.cameraMode=1;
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

    auto item=[&](unsigned id,unsigned flags){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvZeldaItem;event.formId=id;event.flags=flags;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));InterlockedExchange64(head,h+1);
    };
    // The debug save is independent of the user's files. Observe it; never grant native items by memory writes.
    proto::InventoryState inv{};std::memcpy(&inv,base+proto::kOffInventory,sizeof(inv));
    std::cout<<"Scene="<<play.sceneNum<<" age="<<save.linkAge<<" hook="<<inv.counts[ITEM_HOOKSHOT]<<" long="<<inv.counts[ITEM_LONGSHOT]<<" boom="<<inv.counts[ITEM_BOOMERANG]<<" bow="<<inv.counts[ITEM_BOW]<<std::endl;

    if(std::string(argv[4])=="inspect") {
        actors([&](uintptr_t at,Actor a){
            std::cout<<"Actor "<<std::hex<<a.id<<std::dec<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" params="<<a.params;
            if(a.id==ACTOR_OBJ_SYOKUDAI){ObjSyokudai torch{};read(at,&torch,sizeof(torch));std::cout<<" lit="<<torch.litTimer;}
            std::cout<<std::endl;
        });
        header->mcPid=0;header->mcHeartbeatMs=0;return 0;
    }
    auto place=[&](Point feet){auto p=ToMinecraft(feet,sky.worldId);mc.x=p.x;mc.y=p.y;mc.z=p.z;};
    uintptr_t torchPtr=0,webPtr=0;ObjSyokudai torch{};BgYdanSp web{};
    actors([&](uintptr_t at,Actor a){
        if(a.id==ACTOR_OBJ_SYOKUDAI){ObjSyokudai t{};if(read(at,&t,sizeof(t))&&t.litTimer!=0){torch=t;torchPtr=at;}}
        if(a.id==ACTOR_BG_YDAN_SP&&a.params==0){webPtr=at;read(at,&web,sizeof(web));}
    });
    if(!torchPtr||!webPtr){std::cerr<<"FAIL fixture lacks lit torch/floor web"<<std::endl;return 1;}
    item(ITEM_STICK,1);
    if(!wait([&]{return player.heldItemAction==PLAYER_IA_DEKU_STICK;},4000)){
        std::cerr<<"FAIL native selected stick action="<<int(player.heldItemAction)<<" flags="<<std::hex<<sky.flags<<std::endl;return 1;
    }
    std::cout<<"PASS selected Deku Stick enters native held-stick action"<<std::endl;
    double rad=sky.yaw*3.141592653589793/180;
    Point target{torch.actor.world.pos.x,torch.actor.world.pos.y+67,torch.actor.world.pos.z};
    place({target.x+std::sin(rad)*60,target.y-0.99*40,target.z-std::cos(rad)*60});
    if(!wait([&]{return player.unk_860>0;},4000)){
        std::cerr<<"FAIL torch ignition action="<<int(player.heldItemAction)<<" tip="<<player.meleeWeaponInfo[0].tip.x<<","<<player.meleeWeaponInfo[0].tip.y<<","<<player.meleeWeaponInfo[0].tip.z<<" target="<<target.x<<","<<target.y<<","<<target.z<<std::endl;return 1;
    }
    std::cout<<"PASS actual native torch ignites Steve's selected Deku Stick"<<std::endl;
    auto original=web.actionFunc;
    // Feed an aimed-tip fixture through normal IPC. This places the horizontal
    // tip inside the native floor-web burn volume; no process memory is written.
    Point webTip{web.dyna.actor.world.pos.x,web.dyna.actor.home.pos.y-5,web.dyna.actor.world.pos.z};
    place({webTip.x+std::sin(rad)*60,webTip.y-0.99*40,webTip.z-std::cos(rad)*60});
    if(!wait([&]{return read(webPtr,&web,sizeof(web))&&web.actionFunc!=original&&web.timer>0;},4000)){
        std::cerr<<"FAIL floor-web burning timer="<<web.timer<<" stickTimer="<<player.unk_860<<" tip="<<player.meleeWeaponInfo[0].tip.x<<","<<player.meleeWeaponInfo[0].tip.y<<","<<player.meleeWeaponInfo[0].tip.z<<" web="<<webTip.x<<","<<webTip.y<<","<<webTip.z<<std::endl;return 1;
    }
    std::cout<<"PASS burning held stick triggers actual Deku Tree floor-web burn"<<std::endl;
    item(ITEM_SWORD_KOKIRI,1);
    if(!wait([&]{return player.heldItemAction!=PLAYER_IA_DEKU_STICK&&player.unk_860==0;},4000)){
        std::cerr<<"FAIL stowing stick retained native flame"<<std::endl;return 1;
    }
    std::cout<<"PASS changing hotbar item stows native stick and extinguishes flame"<<std::endl;
    // Repeated ground/airborne edge crossings cannot latch Link's native ledge
    // action or restore a stale location while Minecraft drives the body.
    constexpr unsigned edgeFlags=PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE|PLAYER_STATE1_CLIMBING_LADDER;
    for(int i=0;i<24;i++){
        Point feet{(i&1)?300.0:0.0,100.0+i*2,0};
        place(feet);mc.flags=proto::kMcInWorld|((i&1)?0:proto::kMcOnGround);
        wait([]{return false;},80);
        if((player.stateFlags1&edgeFlags)||std::abs(player.actor.world.pos.x-feet.x)>0.1||std::abs(player.actor.world.pos.y-feet.y)>0.1){
            std::cerr<<"FAIL native edge movement mismatch/ledge flags "<<std::hex<<player.stateFlags1<<std::dec<<std::endl;return 1;
        }
    }
    std::cout<<"PASS native Link attachment follows edge motion without ledge action latch"<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;return 0;
}
