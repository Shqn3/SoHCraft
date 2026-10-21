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
    sky.posX=100;sky.posY=10;sky.posZ=100;sky.teleportSeq=123;sky.collisionEpoch=1;
    sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    SharedHealth health;health.session=12345;health.Begin(0);
    int nativeHealth=32,capacity=48;health.Export(nativeHealth,capacity,sky);
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> triangles={{{64,10,64,128,10,64,128,10,128},0},{{64,10,64,128,10,128,64,10,128},0}};
    for(int x=10;x<=15;++x)for(int y=0;y<=2;++y)for(int z=10;z<=15;++z) {
        auto bytes=TrianglePacket(triangles,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));
    }
    auto key=[&](unsigned code){link.PushInput(proto::kInKey,code,1);link.PushInput(proto::kInKey,code,0);};
    auto command=[&](std::string text){key(56);std::this_thread::sleep_for(std::chrono::milliseconds(250));
        for(char c:text.substr(1))link.PushInput(proto::kInText,0,c);
        std::this_thread::sleep_for(std::chrono::milliseconds(80));key(40);
    };
    auto start=Clock::now(),phaseStart=start;unsigned phase=0;bool prepared=false;
    auto elapsed=[&]{return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-phaseStart).count();};
    auto advance=[&]{++phase;phaseStart=Clock::now();};
    auto equal=[](float a,float b){return std::abs(a-b)<0.02f;};
    while(Clock::now()-start<std::chrono::seconds(150)) {
        link.Heartbeat();link.WriteSkyState(sky);link.DrainRender([](unsigned,const uint8_t*,unsigned){},8ull<<20);
        proto::McState mc{};link.ReadMcState(mc);
        bool ready=link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq;
        if(phase==0 && !prepared && ready && mc.healthSession==health.session) {
            command("/clear @s");command("/effect clear @s");command("/gamerule minecraft:natural_health_regeneration false");
            // Joining/terrain startup can take several regeneration ticks.
            // Begin a fresh health ledger after disabling test-world regeneration.
            prepared=true;health.Begin(0);health.Export(nativeHealth,capacity,sky);
        } else if(phase==0 && prepared && ready && mc.healthSession==health.session && equal(mc.health,4) && equal(mc.maxHealth,6)) {
            std::cout<<"Initial native hearts: "<<mc.health<<"/"<<mc.maxHealth<<std::endl;
            nativeHealth=48;health.Export(nativeHealth,capacity,sky);advance();
        // A newly joined/respawned Minecraft player has a short native grace
        // period. Let it expire before asserting ordinary damage behavior.
        } else if(phase==1 && elapsed()>4000 && equal(mc.health,6) && mc.healthRevision==sky.healthRevision) {
            if(std::abs(mc.healthDelta)>0.001) {std::cerr<<"FAILED native healing echoed as MC delta\n";return 1;}
            std::cout<<"Native healing arrived without an echo"<<std::endl;
            command("/damage @s 2 minecraft:generic");advance();
        } else if(phase==2 && elapsed()>500 && equal(mc.health,4) && std::abs(mc.healthDelta+2)<0.001) {
            nativeHealth=health.Import(nativeHealth,capacity,mc);
            if(nativeHealth!=32){std::cerr<<"FAILED Minecraft damage conversion\n";return 1;}
            health.Export(nativeHealth,capacity,sky);advance();
        } else if(phase==3 && elapsed()>1000 && equal(mc.health,4) && mc.healthRevision==sky.healthRevision) {
            if(health.Import(nativeHealth,capacity,mc)!=32){std::cerr<<"FAILED hit repeated\n";return 1;}
            std::cout<<"Minecraft damage reached Zelda exactly once"<<std::endl;
            nativeHealth-=8;health.Export(nativeHealth,capacity,sky);advance();
        } else if(phase==4 && elapsed()>600 && equal(mc.health,3) && mc.healthRevision==sky.healthRevision) {
            if(std::abs(mc.healthDelta+2)>0.001){std::cerr<<"FAILED native damage echo\n";return 1;}
            std::cout<<"Native damage arrived without an echo"<<std::endl;
            command("/effect give @s minecraft:instant_health 1 0 true");advance();
        } else if(phase==5 && elapsed()>500 && equal(mc.health,6) && std::abs(mc.healthDelta-1)<0.001) {
            nativeHealth=health.Import(nativeHealth,capacity,mc);
            if(nativeHealth!=48){std::cerr<<"FAILED Minecraft heal conversion\n";return 1;}
            capacity=nativeHealth=64;health.Export(nativeHealth,capacity,sky);advance();
        } else if(phase==6 && elapsed()>800 && equal(mc.health,8) && equal(mc.maxHealth,8)) {
            std::cout<<"Minecraft healing and native heart container synchronized"<<std::endl;
            command("/kill @s");advance();
        } else if(phase==7 && elapsed()>500 && equal(mc.health,0)) {
            nativeHealth=health.Import(nativeHealth,capacity,mc);
            if(nativeHealth!=0){std::cerr<<"FAILED Minecraft death did not reach Zelda; delta="<<mc.healthDelta<<"\n";return 1;}
            health.Export(nativeHealth,capacity,sky);advance();
        } else if(phase==8 && elapsed()>1200) {
            if(!equal(mc.health,0)){std::cerr<<"FAILED old positive snapshot resurrected Steve\n";return 1;}
            std::cout<<"Death stayed synchronized while Zelda handled game over"<<std::endl;
            nativeHealth=48;health.Export(nativeHealth,capacity,sky);advance();
        } else if(phase==9 && elapsed()>1000 && !(mc.flags&proto::kMcDead) && equal(mc.health,6) && equal(mc.maxHealth,8)) {
            if(health.Import(nativeHealth,capacity,mc)!=48){std::cerr<<"FAILED respawn health echoed\n";return 1;}
            if(mc.flags&proto::kMcScreenOpen){std::cerr<<"FAILED Minecraft death screen remained after native respawn\n";return 1;}
            key(10);advance();
        } else if(phase==10) {
            proto::McEvent event{};
            while(link.PopEvent(event)) if(event.type==proto::kEvNativeInteract) {
                std::cout<<"PASS: real Minecraft server/client shared hearts, native damage/healing, MC damage/healing, capacity, death/native-driven respawn and G interaction routing"<<std::endl;
                return 0;
            }
        }
        if(phase>0 && elapsed()>12000){std::cerr<<"FAILED phase "<<phase<<" health="<<mc.health<<"/"<<mc.maxHealth<<" delta="<<mc.healthDelta<<" ack="<<mc.healthRevision<<" command="<<sky.healthRevision<<" flags="<<mc.flags<<"\n";return 1;}
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAILED Minecraft health session did not become ready\n";return 1;
}
