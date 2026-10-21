#include <fstream>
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

    unsigned shots=0;bool lastFlight=false,firstFiredHeld=false,firstCaughtHeld=false,badAim=false,badCamera=false,secondCaught=false,badTarget=false;
    auto until=Clock::now()+std::chrono::seconds(120);
    while(Clock::now()<until) {
        if(snapshot()) {
            proto::SkyState sky{};proto::McState mc{};
            std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));std::memcpy(&mc,base+proto::kOffMcState,sizeof(mc));
            bool flight=false,caught=false,boom=false;
            for(auto& list:play.actorCtx.actorLists){auto at=reinterpret_cast<uintptr_t>(list.head);for(int i=0;i<512&&at;++i){Actor a{};if(!read(at,&a,sizeof(a)))break;
                if(a.id==ACTOR_ARMS_HOOK&&a.update){ArmsHook h{};read(at,&h,sizeof(h));flight=h.timer>0;caught=h.timer==0&&player.heldActor==reinterpret_cast<Actor*>(at);}
                if(a.id==ACTOR_EN_BOOM&&a.update){EnBoom b{};read(at,&b,sizeof(b));flight=true;boom=true;badTarget|=b.returnTimer>0&&b.moveTo!=nullptr;}
                at=reinterpret_cast<uintptr_t>(a.next);}}
            if(player.stateFlags1&PLAYER_STATE1_BOOMERANG_THROWN)boom=true;
            if(shots && !flight && !player.heldActor && !(player.stateFlags1&PLAYER_STATE1_BOOMERANG_THROWN))caught=true;
            if(flight&&!lastFlight){++shots;std::cout<<"flight="<<shots<<" held="<<bool(mc.flags&proto::kMcZeldaUse)<<std::endl;if(shots==1)firstFiredHeld=mc.flags&proto::kMcZeldaUse;}
            lastFlight=flight;
            if(shots){badAim|=player.unk_6AD==2 || (player.stateFlags1&(PLAYER_STATE1_PARALLEL|PLAYER_STATE1_HOSTILE_LOCK_ON));badCamera|=bool(sky.flags&proto::kSkyNativeCamera);}
            if(caught&&!(sky.flags&proto::kSkyNativePlayer)){if(shots==1&&(mc.flags&proto::kMcZeldaUse))firstCaughtHeld=true;if(shots==2)secondCaught=true;}
            std::ifstream log("client/tool-view-client.log");std::string report((std::istreambuf_iterator<char>(log)),{});
            if(report.find("DONE actual linked click tool")!=std::string::npos){
                if(shots!=2||!firstFiredHeld||!firstCaughtHeld||!secondCaught||badAim||badCamera||badTarget){std::cerr<<"FAIL shots="<<shots<<" heldFire="<<firstFiredHeld<<" heldCatch="<<firstCaughtHeld<<" secondCatch="<<secondCaught<<" aim="<<badAim<<" camera="<<badCamera<<std::endl;return 1;}
                std::cout<<"PASS actual Minecraft right-click fires while held once, quick tap fires again, both catch without native aim or frozen Steve"<<std::endl;return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL observer timed out shots="<<shots<<std::endl;return 1;
}
