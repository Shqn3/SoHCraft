#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Mb/z_en_mb.h"
#include "Protocol.h"
#include "Coordinates.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <filesystem>
#include <cstring>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,proto::kMappingName);
    auto* base=mapping?static_cast<const unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes)):nullptr;
    if(!base)return 3;
    auto* header=reinterpret_cast<const proto::Header*>(base);
    if(header->version!=proto::kVersion)return 4;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,header->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process || !QueryFullProcessImageNameW(process,0,path,&size) || std::filesystem::path(path)!=std::filesystem::absolute(argv[2]))return 5;
    HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,header->skyrimPid);
    MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(modules,&module))return 6;
    auto global=std::stoull(argv[1],nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);
    auto read=[&](uintptr_t at,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<void*>(at),data,bytes,&got)&&got==bytes;};
    static PlayState play{};static proto::ActorBodies bodies{};proto::SkyState sky{};
    auto until=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    while(std::chrono::steady_clock::now()<until) {
        uintptr_t ptr=0;
        if(read(global,&ptr,sizeof(ptr)) && ptr && read(ptr,&play,sizeof(play))) {
            auto* shared=reinterpret_cast<const proto::ActorBodies*>(base+proto::kOffActorBodies);
            LONG before=*reinterpret_cast<const volatile LONG*>(&shared->seq);if(before&1)continue;
            std::memcpy(&bodies,shared,sizeof(bodies));MemoryBarrier();
            if(before!=*reinterpret_cast<const volatile LONG*>(&shared->seq))continue;
            std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));
            auto actor=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_ENEMY].head);
            for(int i=0;i<512 && actor;++i) {
                Actor a{};if(!read(actor,&a,sizeof(a)))break;
                if(a.id==ACTOR_EN_MB && a.params==0) {
                    EnMb mob{};if(!read(actor,&mob,sizeof(mob)))return 7;
                    auto& d=mob.hitbox.dim;
                    for(unsigned j=0;j<std::min(bodies.count,proto::kMaxActorBodies);++j) {
                        auto& b=bodies.bodies[j];auto pos=ToZelda({b.x,b.y,b.z},sky.worldId);
                        if(std::abs(pos.x-d.pos.x)>0.2 || std::abs(pos.y-(d.pos.y+d.yShift))>0.2 || std::abs(pos.z-d.pos.z)>0.2)continue;
                        if(std::abs(b.radius*40-d.radius)>1e-4 || std::abs(b.height*40-d.height)>1e-4 || d.radius!=45 || d.height!=170)return 8;
                        std::cout<<"PASS actual Sacred Forest Meadow Club Moblin exports native 45-unit radius / 170-unit height at its OC center; body id="<<b.formId
                            <<" native center="<<d.pos.x<<","<<d.pos.y+d.yShift<<","<<d.pos.z<<" scene="<<play.sceneNum<<std::endl;
                        return 0;
                    }
                    std::cout<<"Club Moblin present at "<<d.pos.x<<","<<d.pos.y<<","<<d.pos.z<<"; waiting for nearby body export"<<std::endl;
                }
                actor=reinterpret_cast<uintptr_t>(a.next);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cerr<<"FAIL no matching actual Club Moblin body export; scene="<<play.sceneNum<<" body count="<<bodies.count<<"\n";return 1;
}
