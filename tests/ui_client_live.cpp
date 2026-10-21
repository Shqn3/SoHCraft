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
            if(sec>10 && inv.revision==1){sky.flags=proto::kSkyInGame|proto::kSkyNativePlayer|proto::kSkyNativeCamera|proto::kSkyMenuOpen;++sky.teleportSeq;inv.revision=2;}
            if(sec>16 && inv.revision==2){sky.flags|=proto::kSkyEnemyMovement;inv.revision=3;}
            if(sec>22 && inv.revision==3){sky.flags&=~proto::kSkyEnemyMovement;sky.flags|=proto::kSkyVaulting;inv.revision=4;}
            if(sec>28 && inv.revision==4){sky.flags=proto::kSkyInGame;++sky.teleportSeq;inv.revision=5;}
            if(sec>34){std::cout<<"PASS DONE actual Minecraft UI handoff host"<<std::endl;return 0;}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL Minecraft enemy probe timeout\n";return 1;
}
