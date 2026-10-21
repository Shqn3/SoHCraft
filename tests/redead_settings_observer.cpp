#include "src/overlays/actors/ovl_En_Rd/z_en_rd.h"
#include <sstream>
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
    if(argc<7) return 2;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\SoHCraft_t1");
    if(!mapping) return 3;
    auto* base=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes));
    if(!base) return 4;
    auto* header=reinterpret_cast<proto::Header*>(base);
    if(header->version!=proto::kVersion) return 5;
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

    bool frozen=false,expired=false,moved=false,fixed=false,sceneFlags=false,drift=false,chasing=false,preferenceSeen=false;int peak=0;
    Vec3f anchor{};
    for(int sample=0;sample<500;++sample){
        proto::SkyState sky{};proto::McState mc{};
        std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));std::memcpy(&mc,base+proto::kOffMcState,sizeof(mc));
        if(chasing && (mc.flags&proto::kMcInWorld) && bool(mc.flags&proto::kMcMarketReDeadFreeze)==(std::string(argv[6])=="1"))preferenceSeen=true;
        if(snapshot()){
            Camera camera{};
            if(play.activeCamera>=0&&play.activeCamera<NUM_CAMS && read(reinterpret_cast<uintptr_t>(play.cameraPtrs[play.activeCamera]),&camera,sizeof(camera)))
                fixed= fixed || camera.setting==CAM_SET_PREREND_FIXED || camera.setting==CAM_SET_PREREND_PIVOT;
            if(player.actor.freezeTimer>0){
                if(!frozen)anchor=player.actor.world.pos;
                frozen=true;peak=std::max(peak,int(player.actor.freezeTimer));
                drift=drift || std::hypot(player.actor.world.pos.x-anchor.x,player.actor.world.pos.z-anchor.z)>0.1;
            } else if(frozen){expired=true;moved=moved || std::hypot(player.actor.world.pos.x-anchor.x,player.actor.world.pos.z-anchor.z)>4;}
            if(player.actor.world.pos.y < -20 || save.health==0){std::cerr<<"FAIL unsafe fixture position or health"<<std::endl;return 1;}
            std::cout<<"frame="<<play.gameplayFrames<<" freeze="<<player.actor.freezeTimer<<" footstep="<<bool(player.stateFlags2&PLAYER_STATE2_FOOTSTEP)<<" nativeFlags="<<player.stateFlags1<<","<<player.stateFlags2<<" mcFlags="<<mc.flags<<" skyFlags="<<sky.flags<<" xyz="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z;
            auto at=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_ENEMY].head);
            for(int i=0;i<32&&at;++i){EnRd a{};if(!read(at,&a,sizeof(a)))break;if(a.actor.id==ACTOR_EN_RD && a.actor.world.pos.x>200){std::cout<<" rdState="<<int(a.unk_31B)<<" rdDistance="<<a.actor.xzDistToPlayer<<" rdCooldown="<<int(a.unk_306)<<" rdFlags="<<int(a.unk_312);sceneFlags=sceneFlags||a.unk_312==0x81;chasing=chasing||(a.unk_31B==4&&a.actor.xzDistToPlayer<150);}at=reinterpret_cast<uintptr_t>(a.actor.next);}
            std::cout<<std::endl;
        }
        if(argc>5){std::ifstream report(argv[5]);std::string text((std::istreambuf_iterator<char>(report)),{});if(text.find("DONE")!=std::string::npos)break;}
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if(std::string(argv[4])=="immune") {
        bool ok=!frozen&&chasing&&fixed&&sceneFlags&&preferenceSeen;
        std::cout<<(ok?"PASS ":"FAIL ")<<"disable-freeze option blocks actual native timer despite ReDead noticing and pursuing Steve"<<std::endl;
        return ok?0:1;
    }
    if(std::string(argv[4])=="verify") {
        auto check=[](bool ok,const char* what){std::cout<<(ok?"PASS ":"FAIL ")<<what<<std::endl;return ok;};
        bool ok=check(frozen&&peak>=30,"actual native ReDead freeze timer starts in Market")
            &check(!drift,"native feet remain locked during the original freeze timer")
            &check(expired&&moved,"native timer expires and Steve movement resumes")
            &check(fixed,"actual Market prerendered camera remains active")
            &check(sceneFlags,"original Market ReDead flags remain 0x81");
        ok &= check(preferenceSeen,"saved Minecraft toggle reaches the actual native bridge flag");
        return ok?0:1;
    }
    return 0;
}
