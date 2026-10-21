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
    bool aimed=false,flew=false,caught=false,badCamera=false;uintptr_t projectile=0;
    auto until=Clock::now()+std::chrono::seconds(100);
    while(Clock::now()<until) {
        if(snapshot()) {
            proto::SkyState sky{};proto::McState mc{};
            std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));std::memcpy(&mc,base+proto::kOffMcState,sizeof(mc));
            if((mc.flags&proto::kMcZeldaUse) && player.unk_6AD==2)aimed=true;
            bool flight=false;uintptr_t held=0;
            for(auto& list:play.actorCtx.actorLists){auto at=reinterpret_cast<uintptr_t>(list.head);for(int i=0;i<512&&at;++i){Actor a{};if(!read(at,&a,sizeof(a)))break;
                if(a.id==ACTOR_ARMS_HOOK&&a.update){ArmsHook h{};read(at,&h,sizeof(h));if(h.timer>0){flight=true;projectile=at;}else if(player.heldActor==reinterpret_cast<Actor*>(at))held=at;}
                if(a.id==ACTOR_EN_BOOM&&a.update){flight=true;projectile=at;}
                at=reinterpret_cast<uintptr_t>(a.next);}}
            if(flight){flew=true;badCamera|=bool(sky.flags&proto::kSkyNativeCamera);}
            caught=flew&&!flight && (held==projectile || player.heldItemAction==PLAYER_IA_BOOMERANG);
            if(aimed&&flew&&caught){
                if(badCamera){std::cerr<<"FAIL real client switched to native camera"<<std::endl;return 1;}
                std::cout<<"PASS actual Minecraft held/released use launches and catches original native actor without switching Steve camera"<<std::endl;return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL observer aim="<<aimed<<" flight="<<flew<<" caught="<<caught<<std::endl;return 1;
}
