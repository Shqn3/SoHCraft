#include "Link.h"
#include "Collision.h"
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
using namespace sohcraft;
using Clock=std::chrono::steady_clock;
int main() {
    auto& link=Link::Get();if(!link.Create()){std::cerr<<"Host mapping is occupied\n";return 2;}
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=91;sky.collisionEpoch=1;sky.teleportSeq=100;
    sky.posX=1000;sky.posY=20;sky.posZ=1000;sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    auto epoch=sky.collisionEpoch;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> floor={{{968,20,968,1032,20,968,1032,20,1032},0},{{968,20,968,1032,20,1032,968,20,1032},0}};
    for(int x=121;x<130;++x)for(int y=1;y<4;++y)for(int z=121;z<130;++z) {
        auto bytes=TrianglePacket(floor,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),bytes.size());
    }
    proto::ActorRecord npc{};npc.formId=1;npc.flags=proto::kActorSolid;npc.x=1000;npc.y=20;npc.z=1003;npc.width=1;npc.height=2;npc.healthFrac=1;
    std::strcpy(npc.name,"Collision test NPC");link.WriteActors(&npc,1);
    proto::ActorBody body{1,0,1000,20,1003,0.5f,2,0};link.WriteActorBodies(&body,1);
    auto key=[&](unsigned code){link.PushInput(proto::kInKey,code,1);link.PushInput(proto::kInKey,code,0);};
    auto command=[&](const char* text){key(56);std::this_thread::sleep_for(std::chrono::milliseconds(200));
        for(const char* p=text+1;*p;++p)link.PushInput(proto::kInText,0,*p);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));key(40);};
    unsigned phase=0;bool slab=false,fence=false,empty=false;auto start=Clock::now(),phaseStart=start;
    auto elapsed=[&](){return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-phaseStart).count();};
    while(Clock::now()-start<std::chrono::seconds(100)) {
        link.Heartbeat();link.WriteSkyState(sky);
        link.DrainRender([&](unsigned type,const std::uint8_t* data,unsigned bytes){
            if(type!=proto::kRenCollision || bytes<16)return;
            proto::RenSolids h;std::memcpy(&h,data,16);
            if(h.sx!=62 || h.sy!=1 || h.sz!=62 || bytes!=16+h.count*24)return;
            if(phase>=5 && !h.count)empty=true;
            for(unsigned i=0;i<h.count;++i){proto::CollisionBox b;std::memcpy(&b,data+16+i*24,24);
                if(std::abs(b.minX-12)<1e-5 && std::abs(b.minY-4)<1e-5 && std::abs(b.minZ-12)<1e-5 && std::abs(b.maxY-b.minY-0.5)<1e-5)slab=true;
                if(b.minX>13 && b.maxX<14 && b.minZ>12 && b.maxZ<13 && std::abs(b.maxY-b.minY-1.5)<1e-5)fence=true;
            }
        },8ull<<20);
        proto::McState mc{};link.ReadMcState(mc);
        bool ready=link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq;
        if(phase==0 && ready){link.PushInput(proto::kInKey,26,1);phase=1;phaseStart=Clock::now();}
        else if(phase==1 && elapsed()>3000){
            link.PushInput(proto::kInKey,26,0);
            if(mc.curZ>1002.201 || mc.curZ<1002.0){std::cerr<<"FAILED: Steve did not stop at NPC body: "<<mc.curZ<<"\n";return 1;}
            std::cout<<"Steve stopped at solid NPC body: z="<<mc.curZ<<std::endl;
            npc.z=1002.6f;body.z=npc.z;link.WriteActors(&npc,1);link.WriteActorBodies(&body,1);phase=2;phaseStart=Clock::now();
        } else if(phase==2 && elapsed()>1500){
            if(mc.curZ>1001.82){std::cerr<<"FAILED: moving NPC did not push stationary Steve clear: "<<mc.curZ<<"\n";return 1;}
            std::cout<<"Moving NPC pushed stationary Steve clear: z="<<mc.curZ<<std::endl;
            link.WriteActors(nullptr,0);link.WriteActorBodies(nullptr,0);link.PushInput(proto::kInKey,26,1);phase=3;phaseStart=Clock::now();
        } else if(phase==3 && elapsed()>2000){
            link.PushInput(proto::kInKey,26,0);
            if(mc.curZ<1003.2){std::cerr<<"FAILED: removed NPC left stale body collision: "<<mc.curZ<<"\n";return 1;}
            std::cout<<"Removing NPC restored passage: z="<<mc.curZ<<std::endl;
            command("/setblock 1004 20 1004 minecraft:oak_slab[type=bottom]");command("/setblock 1005 20 1004 minecraft:oak_fence");
            phase=4;phaseStart=Clock::now();
        } else if(phase==4 && elapsed()>3000 && slab && fence){
            std::cout<<"Received exact slab half-height and fence 1.5-block collision boxes"<<std::endl;
            command("/setblock 1004 20 1004 minecraft:air");command("/setblock 1005 20 1004 minecraft:air");
            phase=5;phaseStart=Clock::now();
        } else if(phase==5 && elapsed()>1000 && empty){
            std::cout<<"PASS: live Steve/NPC solidity, moving-actor separation, removal, exact block collision export and collision removal"<<std::endl;return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::cerr<<"FAILED: timeout phase="<<phase<<" slab="<<slab<<" fence="<<fence<<" empty="<<empty<<"\n";return 1;
}
