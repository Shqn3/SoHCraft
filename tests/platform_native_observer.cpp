#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "Protocol.h"
#include "Coordinates.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <filesystem>
#include <cmath>
#include <memory>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=4)return 2;HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,proto::kMappingName);if(!mapping)return 3;
    auto* base=static_cast<const unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes));if(!base)return 4;
    auto* header=reinterpret_cast<const proto::Header*>(base);if(header->version!=proto::kVersion)return 5;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,header->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process || !QueryFullProcessImageNameW(process,0,path,&size) || std::filesystem::path(path)!=std::filesystem::absolute(argv[3]))return 6;
    HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,header->skyrimPid);MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(modules,&module))return 7;
    auto address=[&](const char* symbol){return std::stoull(symbol,nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);};
    auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<const void*>(addr),data,bytes,&got)&&got==bytes;};
    auto copy=[&](size_t offset,void* out,size_t size){for(int attempt=0;attempt<5;attempt++){
        auto seq=*reinterpret_cast<const volatile unsigned*>(base+offset);if(!seq || (seq&1))continue;
        std::memcpy(out,base+offset,size);MemoryBarrier();if(seq==*reinterpret_cast<const volatile unsigned*>(base+offset))return true;
    }return false;};
    auto table=std::make_unique<proto::Platforms>();static PlayState play{};proto::McState mc{};proto::SkyState sky{};Player player{};
    uintptr_t ptr=0;unsigned samples=0,grounded=0;double maxGap=0;auto start=std::chrono::steady_clock::now(),ready=start;bool running=false;
    auto lastDiagnostic=start;
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(100)) {
        if(std::chrono::steady_clock::now()-lastDiagnostic>std::chrono::seconds(1)) {
            lastDiagnostic=std::chrono::steady_clock::now();
            copy(proto::kOffMcState,&mc,sizeof(mc));copy(proto::kOffSkyState,&sky,sizeof(sky));
            read(address(argv[1]),&ptr,sizeof(ptr));if(ptr)read(ptr,&play,sizeof(play));
            read(reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head),&player,sizeof(player));
            std::cout<<"STATE sky="<<sky.flags<<" mc="<<mc.flags<<" support="<<mc.platformId<<" bg="<<player.actor.floorBgId<<" ground="<<player.actor.bgCheckFlags<<" floor="<<player.actor.floorHeight<<" nativeY="<<player.actor.world.pos.y<<" mcY="<<mc.y*40<<" state="<<player.stateFlags1<<" tp="<<sky.teleportSeq<<" ack="<<mc.teleportAck<<std::endl;
            if(argc==4 && !running && std::chrono::steady_clock::now()-start<std::chrono::seconds(2)) {
                for(int cat=0;cat<ACTORCAT_MAX;cat++) {
                    uintptr_t actorPtr=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[cat].head);
                    for(int i=0;actorPtr && i<100;i++) {Actor a{};if(!read(actorPtr,&a,sizeof(a)))break;
                        std::cout<<"ACTOR "<<a.id<<" params="<<a.params<<" xyz="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<std::endl;actorPtr=reinterpret_cast<uintptr_t>(a.next);
                    }
                }
                copy(proto::kOffPlatforms,table.get(),sizeof(*table));
                for(unsigned i=0;i<table->count;i++){auto r=table->records[i];std::cout<<"PLATFORM "<<r.id<<" xyz="<<r.x<<","<<r.y<<","<<r.z<<" tris="<<r.count<<std::endl;}
            }
        }
        if(copy(proto::kOffMcState,&mc,sizeof(mc)) && copy(proto::kOffSkyState,&sky,sizeof(sky)) && mc.platformId && (mc.flags&proto::kMcOnGround)
            && !(sky.flags&(proto::kSkyLoading|proto::kSkyMenuOpen|proto::kSkyNativePlayer)) && copy(proto::kOffPlatforms,table.get(),sizeof(*table))
            && read(address(argv[1]),&ptr,sizeof(ptr)) && ptr && read(ptr,&play,sizeof(play))
            && read(reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head),&player,sizeof(player))) {
            if(!running){running=true;ready=std::chrono::steady_clock::now();}
            ++samples;int bg=player.actor.floorBgId;
            bool contact=(player.actor.bgCheckFlags&1) && bg>=0 && bg<BG_ACTOR_MAX;
            if(contact) {
                auto pos=ToMinecraft({play.colCtx.dyna.bgActors[bg].curTransform.pos.x,play.colCtx.dyna.bgActors[bg].curTransform.pos.y,play.colCtx.dyna.bgActors[bg].curTransform.pos.z},sky.worldId);
                bool matches=false;for(unsigned i=0;i<table->count;i++)if(table->records[i].id==mc.platformId)matches=std::hypot(table->records[i].x-pos.x,table->records[i].z-pos.z)<0.5;
                if(matches) {++grounded;maxGap=std::max(maxGap,std::abs(mc.y*40-player.actor.floorHeight));}
            }
        }
        if(running && std::chrono::steady_clock::now()-ready>std::chrono::seconds(5))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    if(samples<80 || grounded<samples*0.85 || maxGap>25) {
        std::cerr<<"FAIL actual Steve native platform support samples="<<samples<<" grounded="<<grounded<<" gap="<<maxGap<<std::endl;return 1;
    }
    std::cout<<"PASS actual Minecraft supporting platform ID refreshes native floor and standing flags samples="<<samples<<" grounded="<<grounded<<" gap="<<maxGap<<std::endl;
}
