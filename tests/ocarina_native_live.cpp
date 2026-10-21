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
#include "src/overlays/actors/ovl_Item_Ocarina/z_item_ocarina.h"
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
        std::cout<<"native-status scene="<<play.sceneNum<<" ocarina="<<unsigned(save.inventory.items[SLOT_OCARINA])<<" obtained="<<bool(save.eventChkInf[4]&8)<<" switch="<<bool(play.actorCtx.flags.swch&8)<<" song="<<bool(save.inventory.questItems&(1u<<QUEST_SONG_TIME))<<" cs="<<unsigned(play.csCtx.state)<<" csFrame="<<play.csCtx.frames<<" msgMode="<<unsigned(play.msgCtx.msgMode)<<" text="<<play.msgCtx.textId<<std::endl;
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



    auto actorAt = [&]() -> uintptr_t {
        for (auto& list : play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512 && at;++i) {Actor a{};if(!read(at,&a,sizeof(a)))break;
                if(a.id==ACTOR_ITEM_OCARINA && a.params==3 && a.update)return at;
                at=reinterpret_cast<uintptr_t>(a.next);
            }
        } return 0;
    };
    uintptr_t ocarinaPtr=0;ItemOcarina ocarina{};
    if(!wait([&]{ocarinaPtr=actorAt();return ocarinaPtr && read(ocarinaPtr,&ocarina,sizeof(ocarina));},10000)) {
        std::cerr<<"FAIL no collectible; scene="<<play.sceneNum<<" event="<<save.eventChkInf[8]<<std::endl;return 10;
    }
    Point target{ocarina.actor.world.pos.x,ocarina.actor.world.pos.y,ocarina.actor.world.pos.z};
    std::cout<<"Original collectible="<<target.x<<","<<target.y<<","<<target.z<<" scene="<<play.sceneNum<<" Fairy Ocarina="<<unsigned(save.inventory.items[SLOT_OCARINA])<<std::endl;
    auto acquired=[&]{return save.inventory.items[SLOT_OCARINA]==ITEM_OCARINA_TIME;};
    auto report=[&](const char* label){
        snapshot();read(ocarinaPtr,&ocarina,sizeof(ocarina));
        std::cout<<label<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z
            <<" flags="<<std::hex<<player.stateFlags1<<","<<player.stateFlags2<<std::dec<<" gi="<<player.getItemId
            <<" waterDepth="<<player.actor.yDistToWater<<" ocarina="<<unsigned(save.inventory.items[SLOT_OCARINA])
            <<" event="<<bool(save.eventChkInf[4]&8)<<" switch="<<bool(play.actorCtx.flags.swch&8)
            <<" parent="<<bool(ocarina.actor.parent)<<" cs="<<unsigned(play.csCtx.state)<<" text="<<std::hex<<play.msgCtx.textId<<std::dec<<std::endl;
    };
    auto position=[&](Point p){auto q=ToMinecraft(p,sky.worldId);mc.x=q.x;mc.y=q.y;mc.z=q.z;};
    mc.flags=proto::kMcInWorld;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    position({target.x+60,target.y,target.z});wait([]{return false;},1500);
    if(acquired()){std::cerr<<"FAIL pickup outside horizontal range"<<std::endl;return 11;}
    report("PASS outside horizontal range");
    position({target.x,target.y+120,target.z});wait([]{return false;},1000);
    if(acquired()){std::cerr<<"FAIL pickup from above water"<<std::endl;return 12;}
    report("PASS above water/outside vertical range");
    position(target);
    bool collected=wait(acquired,7000);report("ordinary sink");
    if(std::string(argv[4])=="before") {
        if(collected){std::cerr<<"FAIL baseline unexpectedly collected"<<std::endl;return 13;}
        mc.flags|=proto::kMcSwimming;interact();
        if(wait(acquired,5000)){std::cerr<<"FAIL baseline sprint-swim unexpectedly collected"<<std::endl;return 14;}
        report("sprint-swim plus G");
        std::cout<<"PASS reproduced original engine rejection for sinking and swimming with G"<<std::endl;
        return 0;
    }
    if(!collected){std::cerr<<"FAIL Steve could not collect"<<std::endl;return 15;}
    if(!(save.eventChkInf[4]&8)||!(play.actorCtx.flags.swch&8)){
        std::cerr<<"FAIL original actor progression not set"<<std::endl;return 16;
    }
    std::cout<<"PASS original Item_Give awarded Ocarina of Time; original actor event/switch set"<<std::endl;
    if(!wait([&]{return play.msgCtx.msgMode==MSGMODE_TEXT_DONE;},10000)){
        report("FAIL item textbox not ready");return 17;
    }
    interact();
    if(!wait([&]{return save.cutsceneTrigger || play.csCtx.state!=0;},15000)){
        report("FAIL original Song of Time cutscene did not start");return 18;
    }
    report("PASS original Song of Time followup started");
    if(!wait([&]{return play.msgCtx.msgMode==MSGMODE_SONG_DEMONSTRATION_SELECT_INSTRUMENT
        || play.msgCtx.msgMode==MSGMODE_SONG_DEMONSTRATION;},60000)){
        report("Song followup observation");
    } else std::cout<<"PASS Song of Time teaching demonstration reached original message engine"<<std::endl;
    return 0;
}
