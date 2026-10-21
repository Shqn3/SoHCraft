#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <memory>
#include <cmath>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=2)return 2;auto& link=Link::Get();if(!link.Create())return 3;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;sky.collisionEpoch=1;sky.teleportSeq=337;
    sky.posX=1001;sky.posY=20;sky.posZ=1000;sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    SharedHealth health;health.Begin(0);health.Export(48,48,sky);
    proto::InventoryState inv{};inv.flags=1;inv.session=health.session;inv.revision=1;inv.age=1;
    std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argv[1]);
    std::fill(std::begin(inv.slots),std::end(inv.slots),255);std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    for(int x=121;x<129;++x)for(int y=1;y<5;++y)for(int z=121;z<129;++z) {
        auto bytes=TrianglePacket({}, {x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));
    }
    auto platforms=std::make_unique<proto::Platforms>();platforms->worldId=42;platforms->epoch=1;platforms->count=1;platforms->triCount=2;
    platforms->records[0]={77,1,0,2,1000,20,1000,{1,0,0,0,1,0,0,0,1},0};
    platforms->triangles[0]={{-3,0,-3,3,0,-3,3,0,3},0};platforms->triangles[1]={{-3,0,-3,3,0,3,-3,0,3},0};
    auto start=std::chrono::steady_clock::now(),readyStart=start;bool ready=false;int lastPhase=0;unsigned lastTick=~0u;
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(160)) {
        link.Heartbeat();proto::McState mc{};link.ReadMcState(mc);
        if(!ready && link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq) {
            ready=true;readyStart=std::chrono::steady_clock::now();std::cout<<"Minecraft connected"<<std::endl;
        }
        auto sec=ready?std::chrono::duration<double>(std::chrono::steady_clock::now()-readyStart).count():0;
        int phase=sec<6?1:sec<12?2:sec<18?3:sec<24?4:sec<30?5:sec<36?6:sec<42?7:sec<48?8:9;
        if(phase!=lastPhase){inv.revision=phase;lastPhase=phase;std::cout<<"Phase "<<phase<<std::endl;}
        unsigned tick=unsigned(sec*20);
        if(tick!=lastTick) {
            lastTick=tick;auto& r=platforms->records[0];
            if(phase==2){r.x=1000+std::floor((sec-6)*20)*0.05;}
            if(phase==3){inv.age=0;r.x=1006;r.y=20+std::floor((sec-12)*20)*0.06;}
            if(phase==4){r.y=27.2-std::floor((sec-18)*20)*0.06;}
            if(phase==5){double angle=std::floor((sec-24)*20)*0.02;r.matrix[0]=r.matrix[8]=std::cos(angle);r.matrix[2]=std::sin(angle);r.matrix[6]=-std::sin(angle);}
            if(phase>=7)platforms->count=platforms->triCount=0;
            if(phase==8){platforms->count=1;platforms->triCount=2;platforms->epoch=2;} // stale epoch must be ignored
            if(phase==9){std::cout<<"DONE platform host"<<std::endl;return 0;}
            link.WritePlatforms(*platforms);
        }
        link.WriteSkyState(sky);link.WriteInventory(inv);
        link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
        proto::McEvent ev{};while(link.PopEvent(ev)){}
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    std::cerr<<"FAIL platform probe timeout\n";return 1;
}
