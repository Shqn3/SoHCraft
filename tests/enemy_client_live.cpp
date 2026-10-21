#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <cstring>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    auto& link=Link::Get();if(!link.Create())return 3;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;
    sky.posX=1000;sky.posY=20;sky.posZ=995;sky.teleportSeq=326;sky.collisionEpoch=1;
    sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;sky.yaw=0;
    SharedHealth health;health.Begin(0);health.Export(48,48,sky);
    proto::InventoryState inv{};inv.flags=1;inv.session=health.session;inv.revision=1;
    std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argv[1]);
    std::fill(std::begin(inv.slots),std::end(inv.slots),255);
    std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> floor={{{968,20,968,1032,20,968,1032,20,1032},0},{{968,20,968,1032,20,1032,968,20,1032},0}};
    for(int x=121;x<130;++x)for(int y=1;y<4;++y)for(int z=121;z<130;++z){auto bytes=TrianglePacket(floor,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));}
    proto::ActorRecord target{};target.formId=77;target.flags=proto::kActorAttackable|proto::kActorHookable|proto::kActorHostile;
    target.x=1000;target.y=20;target.z=1000;target.width=0.6;target.height=1.8;target.healthFrac=1;std::strcpy(target.name,"Gold Skulltula fixture");
    link.WriteActors(&target,1);
    auto start=std::chrono::steady_clock::now(),readyStart=start;bool ready=false;
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(150)) {
        link.Heartbeat();link.WriteSkyState(sky);link.WriteInventory(inv);
        link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
        proto::McState mc{};link.ReadMcState(mc);proto::McEvent ev{};while(link.PopEvent(ev)){}
        if(!ready && link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq) {
            ready=true;readyStart=std::chrono::steady_clock::now();std::cout<<"Minecraft connected"<<std::endl;
        }
        if(ready) {
            auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-readyStart).count();
            if(sec>12 && inv.revision==1){sky.flags=proto::kSkyInGame|proto::kSkyNativePlayer|proto::kSkyEnemyMovement|proto::kSkyMenuOpen;++sky.teleportSeq;inv.revision=2;std::cout<<"Freeze phase"<<std::endl;}
            if(sec>17 && inv.revision==2){inv.revision=3;std::cout<<"Knockback phase"<<std::endl;}
            if(inv.revision==3)sky.posX=1000+std::min(sec-17,6.0)*0.5;
            if(sec>24 && inv.revision==3){sky.flags=proto::kSkyInGame;++sky.teleportSeq;inv.revision=4;std::cout<<"Return Minecraft movement"<<std::endl;}
            if(sec>32){std::cout<<"DONE live enemy interaction host"<<std::endl;return 0;}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL Minecraft enemy probe timeout\n";return 1;
}
