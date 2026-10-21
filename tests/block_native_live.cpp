#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "Protocol.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <thread>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=3) return 2;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,proto::kMappingName);
    if(!mapping) return 3;
    auto* base=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,proto::kMappingBytes));
    if(!base) return 4;
    auto* ipc=reinterpret_cast<proto::Header*>(base);
    if(ipc->version!=proto::kVersion) return 5;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,ipc->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process || !QueryFullProcessImageNameW(process,0,path,&size) || std::filesystem::path(path)!=std::filesystem::absolute(argv[2])) return 6;
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,ipc->skyrimPid);
    MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(snap,&module)) return 7;
    uintptr_t global=std::stoull(argv[1],nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);
    auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<void*>(addr),data,bytes,&got)&&got==bytes;};
    auto packet=[&](const proto::RenSolids& section,const proto::CollisionBox* box){
        auto* ring=base+proto::kOffRenderRing;
        auto* head=reinterpret_cast<LONG64*>(ring);
        auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        unsigned bytes=16+section.count*24,total=(8+bytes+7)&~7;
        auto write=[&](uint64_t at,const void* data,unsigned n){std::memcpy(ring+proto::kRenRingDataOff+at%proto::kRenRingDataBytes,data,n);};
        uint64_t h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);
        if(h-t+total>proto::kRenRingDataBytes || h%proto::kRenRingDataBytes+total>proto::kRenRingDataBytes) return false;
        unsigned header[]={proto::kRenCollision,bytes};write(h,header,8);write(h+8,&section,16);
        if(box)write(h+24,box,24);InterlockedExchange64(head,h+total);return true;
    };
    static PlayState play{};uintptr_t ptr=0;
    auto snapshot=[&](){return read(global,&ptr,sizeof(ptr)) && ptr && read(ptr,&play,sizeof(play));};
    auto find=[&](){for(int i=0;i<BG_ACTOR_MAX;++i) if((play.colCtx.dyna.bgActorFlags[i]&3)==1) {
        Actor actor{};if(read(reinterpret_cast<uintptr_t>(play.colCtx.dyna.bgActors[i].actor),&actor,sizeof(actor)) && actor.id==-1)return i;
    }
        return -1;
    };
    Player player{};proto::SkyState sky{};
    auto start=std::chrono::steady_clock::now();
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(15)) {
        std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));
        if(!(sky.seq&1) && (sky.flags&proto::kSkyInGame) && !(sky.flags&proto::kSkyLoading) && snapshot() && read(reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head),&player,sizeof(player)))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if(!ptr || !(sky.flags&proto::kSkyInGame)) return 8;
    int sx=int(std::floor(sky.posX/16)),sy=int(std::floor(sky.posY/16)),sz=int(std::floor(sky.posZ/16));
    float x=sky.posX-sx*16,y=sky.posY-sy*16,z=sky.posZ-sz*16;
    proto::RenSolids section{sx,sy,sz,1};proto::CollisionBox box{x-1,y-0.05f,z-1,x+1,y+1,z+1};
    if(!packet(section,&box)) return 9;
    bool registered=false,floorHit=false;int id=-1;
    for(int i=0;i<120;++i) {
        if(snapshot() && (id=find())>=0) {
            auto& bg=play.colCtx.dyna.bgActors[id];CollisionHeader header{};
            if(read(reinterpret_cast<uintptr_t>(bg.colHeader),&header,sizeof(header)) && header.numVertices==8 && header.numPolygons==12 &&
                bg.dynaLookup.floor.head!=0xFFFF && bg.dynaLookup.wall.head!=0xFFFF && bg.dynaLookup.ceiling.head!=0xFFFF) registered=true;
            if(read(reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head),&player,sizeof(player)) && player.actor.floorBgId==id)floorHit=true;
        }
        if(registered && floorHit)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cout<<"Native block terrain registered="<<registered<<" player landed on block="<<floorHit<<" bgId="<<id<<" capacity="<<play.colCtx.dyna.vtxListMax<<","<<play.colCtx.dyna.polyListMax<<"\n";
    section.count=0;packet(section,nullptr);
    bool removed=false;for(int i=0;i<60;++i) {std::this_thread::sleep_for(std::chrono::milliseconds(50));if(snapshot() && find()<0){removed=true;break;}}
    if(registered && floorHit && removed) {std::cout<<"PASS: actual SoH dynamic floor/wall/ceiling lookup, native player floor contact, and terrain removal\n";return 0;}
    std::cerr<<"FAILED: actual native block physics: registered="<<registered<<" floor="<<floorHit<<" removed="<<removed<<"\n";return 1;
}
