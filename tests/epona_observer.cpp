#include <fstream>
#include "src/overlays/actors/ovl_En_Horse/z_en_horse.h"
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

    bool mounted=false,dismounted=false,remounted=false,moved=false,steered=false,spur=false;
    float firstX=0,firstZ=0;short firstYaw=0;int lastBoosts=6;
    auto until=Clock::now()+std::chrono::seconds(160);
    while(Clock::now()<until) {
        if(snapshot()) {
            bool riding=(player.stateFlags1&PLAYER_STATE1_ON_HORSE)&&player.rideActor;
            if(riding) {
                EnHorse horse{};if(read(reinterpret_cast<uintptr_t>(player.rideActor),&horse,sizeof(horse))&&horse.actor.id==ACTOR_EN_HORSE) {
                    if(!mounted){mounted=true;firstX=horse.actor.world.pos.x;firstZ=horse.actor.world.pos.z;firstYaw=horse.actor.shape.rot.y;std::cout<<"native mounted Epona initial position "<<firstX<<","<<firstZ<<std::endl;}
                    if(dismounted)remounted=true;
                    moved|=std::hypot(horse.actor.world.pos.x-firstX,horse.actor.world.pos.z-firstZ)>80;
                    steered|=std::abs(short(horse.actor.shape.rot.y-firstYaw))>1000;
                    spur|=horse.numBoosts<lastBoosts;lastBoosts=horse.numBoosts;
                    proto::SkyState sky{};std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));
                    // Native flags become available after the Minecraft connection establishes ownership.
                }
            }else if(mounted)dismounted=true;
            std::ifstream f("client/epona-client.log");std::string log((std::istreambuf_iterator<char>(f)),{});
            if(log.find("DONE real Minecraft Epona")!=std::string::npos){
                std::cout<<"mounted="<<mounted<<" moved="<<moved<<" steered="<<steered<<" spur="<<spur<<" dismounted="<<dismounted<<" remounted="<<remounted<<std::endl;
                if(!(mounted&&moved&&steered&&spur&&dismounted&&remounted)){std::cerr<<"FAIL native horse cycle incomplete"<<std::endl;return 1;}
                std::cout<<"PASS original EnHorse moves, turns, consumes carrots, dismounts and remounts under real Minecraft control"<<std::endl;return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL native riding observer timed out"<<std::endl;return 1;
}
