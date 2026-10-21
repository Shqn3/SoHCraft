#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"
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
    if(argc!=4 && argc!=5) return 2;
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
    if(argc==5) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512 && at;++i) {
                Actor actor{};if(!read(at,&actor,sizeof(actor)))break;
                std::cout<<"Actor "<<std::hex<<actor.id<<std::dec<<" pos="<<actor.world.pos.x<<","<<actor.world.pos.y<<","<<actor.world.pos.z<<" yaw="<<actor.shape.rot.y<<" params="<<actor.params<<std::endl;
                at=reinterpret_cast<uintptr_t>(actor.next);
            }
        }
        header->mcPid=0;header->mcHeartbeatMs=0;return 0;
    }
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    if(!wait([&]{return (sky.flags&proto::kSkyInGame) && sky.healthRevision!=0;},2000))return 9;
    int initialHealth=save.health;mc.healthDelta=-1;
    if(!wait([&]{return save.health==initialHealth-8;},3000)) {std::cerr<<"FAILED native health import: "<<initialHealth<<" -> "<<save.health<<"\n";return 1;}
    mc.healthDelta=0;if(!wait([&]{return save.health==initialHealth;},3000)){std::cerr<<"FAILED native heal import\n";return 1;}
    std::cout<<"Native save health accepted one MC hit and heal without a puppet overwrite"<<std::endl;
    int originalShield=player.currentShield;mc.flags|=proto::kMcShield|proto::kMcBlocking;
    bool shield=wait([&]{
        if(!(player.stateFlags1&PLAYER_STATE1_SHIELDING) || player.currentShield!=PLAYER_SHIELD_HYLIAN)return false;
        bool ac=false,at=false;auto expected=playerPtr+offsetof(Player,shieldQuad);
        for(int i=0;i<play.colChkCtx.colACCount;++i)if(reinterpret_cast<uintptr_t>(play.colChkCtx.colAC[i])==expected)ac=true;
        for(int i=0;i<play.colChkCtx.colATCount;++i)if(reinterpret_cast<uintptr_t>(play.colChkCtx.colAT[i])==expected)at=true;
        return ac && at && std::abs(player.shieldQuad.dim.quad[0].y-player.shieldQuad.dim.quad[2].y)>20;
    },4000);
    if(!shield){std::cerr<<"FAILED native shield: flags="<<player.stateFlags1<<" shield="<<int(player.currentShield)<<" AC="<<play.colChkCtx.colACCount<<" AT="<<play.colChkCtx.colATCount<<" quad y="<<player.shieldQuad.dim.quad[0].y<<","<<player.shieldQuad.dim.quad[1].y<<","<<player.shieldQuad.dim.quad[2].y<<","<<player.shieldQuad.dim.quad[3].y<<"\n";return 1;}
    mc.flags&=~(proto::kMcShield|proto::kMcBlocking);
    if(!wait([&]{return !(player.stateFlags1&PLAYER_STATE1_SHIELDING) && player.currentShield==originalShield;},3000)){std::cerr<<"FAILED restore native shield\n";return 1;}
    std::cout<<"Minecraft blocking registered the real native shield quad; release restored Link's equipment"<<std::endl;
    Actor chestActor{},doorActor{};uintptr_t chestPtr=0,doorPtr=0;
    for(auto& list:play.actorCtx.actorLists) {
        auto actorPtr=reinterpret_cast<uintptr_t>(list.head);
        for(int i=0;i<512 && actorPtr;++i) {
            Actor actor{};if(!read(actorPtr,&actor,sizeof(actor)))break;
            std::cout<<"Actor "<<std::hex<<actor.id<<std::dec<<" cat="<<int(actor.category)<<" pos="<<actor.world.pos.x<<","<<actor.world.pos.y<<","<<actor.world.pos.z<<" yaw="<<actor.shape.rot.y<<" params="<<actor.params<<std::endl;
            if(actor.id==ACTOR_EN_BOX && !(play.actorCtx.flags.chest&(1u<<(actor.params&31)))) {chestPtr=actorPtr;chestActor=actor;}
            if((actor.id==ACTOR_EN_DOOR && ((actor.params>>7)&7)!=DOOR_CHECKABLE)
                || actor.id==ACTOR_DOOR_SHUTTER) {doorPtr=actorPtr;doorActor=actor;}
            actorPtr=reinterpret_cast<uintptr_t>(actor.next);
        }
    }
    std::cout<<"Scene="<<play.sceneNum<<" chest="<<chestPtr<<" door="<<doorPtr<<std::endl;
    if(!chestPtr || !doorPtr){std::cerr<<"FAILED test scene must contain an unopened chest and door\n";return 1;}
    double angle=chestActor.shape.rot.y*3.141592653589793/32768;
    auto pos=ToMinecraft({chestActor.world.pos.x-30*std::sin(angle),chestActor.world.pos.y,chestActor.world.pos.z-30*std::cos(angle)},sky.worldId);
    mc.x=pos.x;mc.y=pos.y;mc.z=pos.z;mc.yaw=ZeldaYawToMinecraft(chestActor.shape.rot.y);
    // Native mouse yaw normally owns facing. Publish a temporary native camera
    // pose via Minecraft yaw is insufficient; select the side matching its live
    // yaw and let the native range offer validate the test location.
    if(!wait([&]{return reinterpret_cast<uintptr_t>(player.interactRangeActor)==chestPtr && player.getItemId<0;},4000)) {
        std::cerr<<"FAILED chest offer at Steve: item="<<player.getItemId<<" yaw="<<player.actor.shape.rot.y<<" chest yaw="<<chestActor.shape.rot.y<<" player="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<"\n";return 1;
    }
    interact();unsigned chestFlag=1u<<(chestActor.params&31);
    bool nativeSequence=false;auto lastPress=Clock::now();
    bool opened=wait([&]{
        if(sky.flags&proto::kSkyNativePlayer)nativeSequence=true;
        if(Clock::now()-lastPress>std::chrono::milliseconds(700) && play.msgCtx.msgLength) {interact();lastPress=Clock::now();}
        return (play.actorCtx.flags.chest&chestFlag) && !(player.stateFlags1&PLAYER_STATE1_IN_CUTSCENE);
    },60000);
    if(!opened || !nativeSequence){std::cerr<<"FAILED native chest handoff: opened="<<opened<<" sequence="<<nativeSequence<<" msg="<<int(play.msgCtx.msgMode)<<" flags="<<player.stateFlags1<<"\n";return 1;}
    std::cout<<"Native chest opened and completed its item dialogue under Minecraft control"<<std::endl;
    angle=doorActor.shape.rot.y*3.141592653589793/32768;
    // The default look yaw is 0 (native south); choose a door side it faces.
    double facing=player.actor.shape.rot.y*3.141592653589793/32768;
    double side=std::cos(angle-facing)>=0 ? -30 : 30;
    pos=ToMinecraft({doorActor.world.pos.x+side*std::sin(angle),doorActor.world.pos.y,doorActor.world.pos.z+side*std::cos(angle)},sky.worldId);
    mc.x=pos.x;mc.y=pos.y;mc.z=pos.z;
    if(!wait([&]{return player.doorType!=PLAYER_DOORTYPE_NONE && reinterpret_cast<uintptr_t>(player.doorActor)==doorPtr;},5000)) {
        std::cerr<<"FAILED door offer at Steve: type="<<int(player.doorType)<<"\n";return 1;
    }
    interact();bool doorOpened=wait([&]{
        if(doorActor.id==ACTOR_DOOR_SHUTTER) {DoorShutter door{};return read(doorPtr,&door,sizeof(door)) && door.unk_164 && (player.stateFlags1&PLAYER_STATE1_IN_CUTSCENE);}
        EnDoor door{};return read(doorPtr,&door,sizeof(door)) && door.playerIsOpening && (player.stateFlags1&PLAYER_STATE1_IN_CUTSCENE);
    },4000);
    if(!doorOpened){std::cerr<<"FAILED native door did not open\n";return 1;}
    std::cout<<"PASS: actual native shared health, shield collision registration/release, chest/item dialogue and door opening through Minecraft interaction IPC"<<std::endl;
    header->mcPid=0;header->mcHeartbeatMs=0;
    return 0;
}
