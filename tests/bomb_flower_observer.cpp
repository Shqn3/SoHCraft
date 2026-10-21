#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Bombf/z_en_bombf.h"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=3)return 2;unsigned pid=std::stoul(argv[1]);
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_INFORMATION,FALSE,pid);
    HANDLE mods=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid);MODULEENTRY32W mod{sizeof(mod)};
    if(!process||!Module32FirstW(mods,&mod))return 3;
    auto read=[&](uintptr_t a,void* d,size_t n){SIZE_T got=0;return ReadProcessMemory(process,(void*)a,d,n,&got)&&got==n;};
    uintptr_t global=std::stoull(argv[2],nullptr,16)-0x140000000ull+(uintptr_t)mod.modBaseAddr,ptr;
    static PlayState play{};Player p{};
    if(!read(global,&ptr,sizeof(ptr))||!read(ptr,&play,sizeof(play))||!read((uintptr_t)play.actorCtx.actorLists[ACTORCAT_PLAYER].head,&p,sizeof(p)))return 4;
    std::cout<<"heldItemAction="<<int(p.heldItemAction)<<" itemAction="<<int(p.itemAction)<<" flags="<<std::hex<<p.stateFlags1<<"/"<<p.stateFlags2
        <<" interact="<<p.interactRangeActor<<" direction="<<p.getItemDirection<<" yaw="<<p.actor.shape.rot.y<<" action="<<(uintptr_t)p.actionFunc-(uintptr_t)mod.modBaseAddr+0x140000000ull<<std::dec<<"\n";
    for(auto& list:play.actorCtx.actorLists)for(uintptr_t at=(uintptr_t)list.head;at;) {
        Actor a{};if(!read(at,&a,sizeof(a)))break;
        if(a.id==ACTOR_EN_BOMBF){EnBombf f{};read(at,&f,sizeof(f));std::cout<<"flower params="<<a.params<<" bank="<<int(a.objBankIndex)<<" room="<<int(a.room)<<" distance="<<a.xzDistToPlayer<<"/"<<a.yDistToPlayer<<" yaw="<<a.yawTowardsPlayer<<" timer="<<f.timer<<" scale="<<f.flowerBombScale<<" flags="<<std::hex<<a.flags<<" action="<<(uintptr_t)f.actionFunc-(uintptr_t)mod.modBaseAddr+0x140000000ull<<std::dec<<"\n";}
        at=(uintptr_t)a.next;
    }
}
