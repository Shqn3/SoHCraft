#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <cmath>
using namespace sohcraft;
using Clock=std::chrono::steady_clock;
int main() {
    auto& link=Link::Get();if(!link.Create())return 2;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;
    sky.posX=100;sky.posY=10;sky.posZ=100;sky.yaw=170;sky.pitch=0;
    sky.teleportSeq=823;sky.collisionEpoch=1;sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    SharedHealth health;health.session=82935;health.Begin(0);health.Export(48,48,sky);
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> tris={{{64,10,64,128,10,64,128,10,128},0},{{64,10,64,128,10,128,64,10,128},0}};
    for(int x=10;x<=15;++x)for(int y=0;y<=6;++y)for(int z=10;z<=15;++z) {
        auto bytes=TrianglePacket(tris,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));
    }
    auto start=Clock::now(),phaseStart=start;unsigned phase=0;
    while(Clock::now()-start<std::chrono::seconds(120)) {
        link.Heartbeat();link.WriteSkyState(sky);link.DrainRender([](unsigned,const uint8_t*,unsigned){},8ull<<20);
        link.AcquireOverlayFrame();
        proto::McState mc{};link.ReadMcState(mc);
        bool ready=link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq;
        auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-phaseStart).count();
        if(phase==0 && ready && elapsed>1500) {
            std::cout<<"Minecraft ready; sweeping north clockwise"<<std::endl;
            phase=1;phaseStart=Clock::now();sky.gameHour=13;
        } else if(phase==1 || phase==2) {
            double yaw=phase==1 ? 170+20*std::min(1.0,elapsed/2500.0) : 190-20*std::min(1.0,elapsed/2500.0);
            sky.yaw=float(std::remainder(yaw,360.0));
            if(elapsed>=2500) {
                ++phase;phaseStart=Clock::now();sky.gameHour=phase==2 ? 14 : 15;
                std::cout<<(phase==2 ? "Sweeping north counterclockwise" : "Repeated north-boundary crossings")<<std::endl;
            }
        } else if(phase==3) {
            sky.yaw=(elapsed/200)%2 ? -179.5f : 179.5f;
            if(elapsed>=4000) {phase=4;phaseStart=Clock::now();sky.gameHour=16;sky.yaw=40;sky.pitch=25;++sky.teleportSeq;}
        } else if(phase==4 && ready && elapsed>=1000) {phase=5;phaseStart=Clock::now();sky.gameHour=17;
        } else if(phase==5 && elapsed>=700) {
            std::cout<<"PASS: real Minecraft first-person north-crossing sweep and teleport completed; inspect the separate render probe report"<<std::endl;return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAILED client did not complete yaw regression phase "<<phase<<"\n";return 1;
}
