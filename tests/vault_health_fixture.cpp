#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <fstream>
using namespace sohcraft;
int main(int argc,char** argv) {
    auto& link=Link::Get(); if(!link.Create())return 3;
    proto::SkyState sky{}; sky.flags=proto::kSkyInGame; sky.worldId=42;
    sky.collisionEpoch=1; sky.teleportSeq=1; sky.posX=100003;sky.posY=20;sky.posZ=100000;
    sky.viewportW=640;sky.viewportH=360;sky.health=sky.maxHealth=20;sky.healthSession=sky.healthRevision=1;
    if(argc>1&&std::string(argv[1])=="guest")sky.posX=200003;
    proto::InventoryState inv{};inv.flags=1;inv.session=inv.revision=1;
    std::fill(std::begin(inv.slots),std::end(inv.slots),255);std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
    std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argc>2?argv[2]:"");
    SharedHealth health;health.Begin(0);int current=48,capacity=48;
    std::string role=argc>1?argv[1]:"host";unsigned prior=0;auto began=GetTickCount64();
    while(GetTickCount64()-began<600000) {
        // A probe creates this marker to exercise a distant scene transition after joining.
        if(sky.teleportSeq==1&&std::ifstream("transition").good()) {sky.posX=500003;sky.posZ=500000;++sky.teleportSeq;++sky.collisionEpoch;}
        
        std::string command="health-command-"+role;
        if(std::ifstream in{command};in>>current>>capacity){in.close();std::remove(command.c_str());}
        proto::McState mc{};if(link.ReadMcState(mc))current=health.Import(current,capacity,mc);
        health.Export(current,capacity,sky);
        if(role=="guest"&&std::ifstream("unlink-guest").good())sky.flags=0;
        link.Heartbeat();link.WriteSkyState(sky);link.WriteInventory(inv);

        if(prior!=sky.collisionEpoch) {
            if(link.WriteCollision(proto::kColClear,&sky.collisionEpoch,4)) {
                int x=int(sky.posX),z=int(sky.posZ);
                std::vector<proto::ColTri> tris{{{float(x-32),20,float(z-32),float(x+32),20,float(z-32),float(x+32),20,float(z+32)},0},
                                               {{float(x-32),20,float(z-32),float(x+32),20,float(z+32),float(x-32),20,float(z+32)},0}};
                for(int rx=x/8-4;rx<=x/8+4;++rx)for(int ry=1;ry<=3;++ry)for(int rz=z/8-4;rz<=z/8+4;++rz) {
                    auto p=TrianglePacket(tris,{rx,ry,rz},sky.collisionEpoch);if(!link.WriteCollision(proto::kColTris,p.data(),unsigned(p.size())))return 4;
                }
                prior=sky.collisionEpoch;std::cout<<"STREAM epoch "<<prior<<std::endl;
            }
        }
        link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
