#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "Protocol.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <filesystem>
#include <cstring>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=5)return 2;
    const wchar_t* name=std::string(argv[2])=="guest"?L"Local\\SoHCraft_p2":proto::kMappingName;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,name);if(!mapping)return 3;
    auto* base=static_cast<const unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes));if(!base)return 4;
    auto* header=reinterpret_cast<const proto::Header*>(base);if(header->version!=proto::kVersion)return 5;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,header->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process||!QueryFullProcessImageNameW(process,0,path,&size)||std::filesystem::path(path)!=std::filesystem::absolute(argv[3]))return 6;
    HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,header->skyrimPid);MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(modules,&module))return 7;
    uintptr_t address=std::stoull(argv[1],nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);
    auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<const void*>(addr),data,bytes,&got)&&got==bytes;};
    auto hash=[&](Player& player){Vec3s joints[24]{};if(!read(reinterpret_cast<uintptr_t>(player.skelAnime.jointTable),joints,sizeof(joints)))return uint64_t(0);uint64_t h=1469598103934665603ull;for(unsigned char c:reinterpret_cast<unsigned char(&)[sizeof(joints)]>(joints)){h^=c;h*=1099511628211ull;}return h;};
    static PlayState play{};auto end=std::chrono::steady_clock::now()+std::chrono::seconds(std::atoi(argv[4]));
    while(std::chrono::steady_clock::now()<end){
        uintptr_t ptr=0;if(read(address,&ptr,sizeof(ptr))&&ptr&&read(ptr,&play,sizeof(play))){
            std::cout<<"{\"role\":\""<<argv[2]<<"\",\"actors\":[";bool first=true;
            for(int cat=0;cat<ACTORCAT_MAX;cat++){
                uintptr_t actorPtr=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[cat].head);
                for(int i=0;actorPtr&&i<100;i++){Actor actor{};if(!read(actorPtr,&actor,sizeof(actor)))break;
                    if(actor.id==ACTOR_PLAYER||(cat==ACTORCAT_NPC&&actor.id==ACTOR_EN_OE2)){
                        Player player{};if(read(actorPtr,&player,sizeof(player))){
                            if(!first)std::cout<<",";first=false;
                            std::cout<<"{\"id\":"<<actor.id<<",\"x\":"<<actor.world.pos.x<<",\"y\":"<<actor.world.pos.y<<",\"z\":"<<actor.world.pos.z<<",\"shadow\":"<<int(actor.shape.shadowAlpha)<<",\"draw\":"<<(actor.draw?1:0)<<",\"joints\":\""<<hash(player)<<"\"}";
                        }
                    }actorPtr=reinterpret_cast<uintptr_t>(actor.next);
                }
            }std::cout<<"]}"<<std::endl;
        }std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    CloseHandle(modules);CloseHandle(process);UnmapViewOfFile(base);CloseHandle(mapping);
}
