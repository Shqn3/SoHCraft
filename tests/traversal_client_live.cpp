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
    auto& link=Link::Get();if(!link.Create()) return 2;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;
    sky.posX=100;sky.posY=10;sky.posZ=101.69;sky.teleportSeq=320;sky.collisionEpoch=1;
    sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    SharedHealth health;health.session=82930;health.Begin(0);health.Export(48,48,sky);
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> tris={
        {{64,10,64,128,10,64,128,10,128},0},{{64,10,64,128,10,128,64,10,128},0},
        {{98,10,102,104,10,102,104,20,102},proto::kTriClimbable},
        {{98,10,102,104,20,102,98,20,102},proto::kTriClimbable}};
    for(int x=10;x<=15;++x)for(int y=0;y<=6;++y)for(int z=10;z<=15;++z) {
        auto bytes=TrianglePacket(tris,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));
    }
    auto key=[&](unsigned sc,bool down){link.PushInput(proto::kInKey,sc,down);};
    auto published=[](){
        HANDLE mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,proto::kMappingName);
        auto* base=static_cast<const uint8_t*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,proto::kMappingBytes));
        uint64_t count=base ? *reinterpret_cast<const uint64_t*>(base+proto::kOffOverlayCtl+8) : 0;
        if(base)UnmapViewOfFile(base);CloseHandle(mapping);return count;
    };
    uint64_t overlayBefore=0;
    auto start=Clock::now(),phaseStart=start;unsigned phase=0;double heldY=0;bool seenAir=false;
    auto elapsed=[&]{return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-phaseStart).count();};
    auto advance=[&]{++phase;phaseStart=Clock::now();};
    while(Clock::now()-start<std::chrono::seconds(120)) {
        link.Heartbeat();link.WriteSkyState(sky);link.DrainRender([](unsigned,const uint8_t*,unsigned){},8ull<<20);
        proto::McState mc{};link.ReadMcState(mc);
        bool ready=link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq;
        if(phase==0 && ready && mc.healthSession==health.session && std::abs(mc.health-6)<0.01) {
            key(26,true);advance();
        } else if(phase==1 && ready && mc.y>12 && (mc.flags&proto::kMcClimbing)) {
            std::cout<<"Native climbable triangles activate real Minecraft ladder movement: y="<<mc.y<<std::endl;
            key(26,false);key(225,true);advance();
        } else if(phase==2 && elapsed()>800) {
            heldY=mc.y;advance();
        } else if(phase==3 && elapsed()>800) {
            if(!(mc.flags&proto::kMcClimbing) || std::abs(mc.y-heldY)>0.12) {
                std::cerr<<"FAILED crouch holds vine: "<<heldY<<" -> "<<mc.y<<"\n";return 1;
            }
            std::cout<<"Crouching holds Steve on the native climbable wall"<<std::endl;
            key(225,false);sky.posZ=100;sky.posY=40;++sky.teleportSeq;advance();
        } else if(phase==4 && ready) {
            if(!(mc.flags&proto::kMcOnGround) && mc.y>20) seenAir=true;
            if(seenAir && (mc.flags&proto::kMcOnGround) && std::abs(mc.y-10)<0.1) {
                if(std::abs(mc.health-6)>0.01 || std::abs(mc.healthDelta)>0.001 || (mc.flags&proto::kMcDead)) {
                    std::cerr<<"FAILED duplicate Minecraft fall damage: health="<<mc.health<<" delta="<<mc.healthDelta<<"\n";return 1;
                }
                std::cout<<"Native climb and fall regression passed"<<std::endl;
                sky.flags=proto::kSkyInGame|proto::kSkyNativePlayer|proto::kSkyNativeCamera|proto::kSkyCrawling|proto::kSkyMenuOpen;
                sky.posY=10;++sky.teleportSeq;advance();
            }
        }
        if(phase==5 && ready && elapsed()>1000 && mc.eyeHeight<0.6f && mc.eyeHeight>0.3f) {
            std::cout<<"Native crawl flag gives real Steve a prone pose and low eye height: "<<mc.eyeHeight<<std::endl;
            sky.flags&=~proto::kSkyCrawling;advance();
        } else if(phase==6 && ready && elapsed()>700 && mc.eyeHeight>1.5f) {
            std::cout<<"Steve stands again after native crawl exit"<<std::endl;
            sky.flags=proto::kSkyInGame|proto::kSkyNativeCamera;++sky.teleportSeq;advance();
        } else if(phase==7 && ready && elapsed()>1200) {overlayBefore=published();key(60,true);key(60,false);advance();
        } else if(phase==8 && ready && (mc.flags&proto::kMcDebugOverlay) && elapsed()>700) {
            if(published()<=overlayBefore) {std::cerr<<"FAILED F3 overlay absent in fixed view\n";return 1;}
            std::cout<<"F3 enables Minecraft debug overlay and fixed-view GPU readback"<<std::endl;
            key(60,true);advance();
        } else if(phase==9 && elapsed()>300) {key(61,true);key(61,false);advance();
        } else if(phase==10 && (mc.flags&proto::kMcScreenOpen)) {
            std::cout<<"F3+F4 opens real Minecraft game-mode switcher"<<std::endl;
            key(60,false);advance();
        } else if(phase==11 && !(mc.flags&proto::kMcScreenOpen) && elapsed()>400) {
            std::cout<<"PASS: authenticated Minecraft native crawl/standing poses, F3 fixed-view debug overlay and F3+F4 game-mode menu, plus climb/fall regressions"<<std::endl;
            return 0;
        }
        if(phase>0 && elapsed()>22000) {
            std::cerr<<"FAILED phase "<<phase<<" y="<<mc.y<<" health="<<mc.health<<" flags="<<mc.flags<<"\n";return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAILED client did not become ready\n";return 1;
}
