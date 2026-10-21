#include <fstream>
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
    HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,proto::kMappingName);
    if(!mapping) return 3;
    auto* base=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes));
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

    bool shot=false,underwater=false,pull=false,recovery=false,climb=false,restored=false;uintptr_t prev=0;
    auto until=Clock::now()+std::chrono::seconds(120);
    while(Clock::now()<until){
        if(snapshot()){
            proto::SkyState sky{};std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));
            for(auto& list:play.actorCtx.actorLists){auto at=reinterpret_cast<uintptr_t>(list.head);for(int i=0;i<512&&at;++i){Actor a{};if(!read(at,&a,sizeof(a)))break;if(a.id==ACTOR_ARMS_HOOK){ArmsHook h{};read(at,&h,sizeof(h));if(h.timer>0){shot=true;underwater|=(player.stateFlags1&PLAYER_STATE1_IN_WATER)&&player.actor.yDistToWater>50;}}at=reinterpret_cast<uintptr_t>(a.next);}}
            pull|=(player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT)!=0;
            recovery|=pull&&(sky.flags&proto::kSkyHookshotMovement)&&!(player.stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
            climb|=(player.stateFlags1&(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE))!=0;
            restored|=recovery&&!(sky.flags&proto::kSkyNativePlayer);
            if(prev!=reinterpret_cast<uintptr_t>(player.actionFunc)){prev=reinterpret_cast<uintptr_t>(player.actionFunc);std::cout<<"action="<<std::hex<<prev-reinterpret_cast<uintptr_t>(module.modBaseAddr)+0x140000000ull<<" flags="<<player.stateFlags1<<","<<player.stateFlags2<<","<<unsigned(player.stateFlags3)<<" sky="<<sky.flags<<std::dec<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" water="<<player.actor.yDistToWater<<" ledge="<<int(player.ledgeClimbType)<<","<<player.yDistToLedge<<std::endl;}
            std::ifstream f("client/hook-water-client.log");std::string log((std::istreambuf_iterator<char>(f)),{});
            if(log.find("DONE real Minecraft")!=std::string::npos||log.find("FAIL ")!=std::string::npos){
                std::cout<<"RESULT shot="<<shot<<" underwater="<<underwater<<" pull="<<pull<<" recovery="<<recovery<<" climb="<<climb<<" restored="<<restored<<std::endl;
                if(!(shot&&pull&&recovery&&restored))return 1;
                std::cout<<"PASS native shot, actual target pull, post-catch recovery and return to Steve"<<std::endl;
                if(std::string(argv[5])=="water"){if(!underwater)return 1;std::cout<<"PASS original hook fires while Link is submerged and off the floor"<<std::endl;}
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    std::cerr<<"FAIL native observer timed out"<<std::endl;return 1;
}
