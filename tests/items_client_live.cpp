#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include "VaultMotion.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <filesystem>
#include <cstring>
#include <cmath>
using namespace sohcraft;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    auto& link=Link::Get();if(!link.Create())return 3;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame|proto::kSkyNativeCamera;sky.worldId=42;sky.posX=100;sky.posY=10;sky.posZ=100;
    sky.teleportSeq=823;sky.collisionEpoch=1;sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    SharedHealth health;health.session=82935;health.Begin(0);health.Export(48,48,sky);
    proto::InventoryState inventory{};inventory.flags=1;inventory.session=901;inventory.revision=1;
    std::snprintf(inventory.assetDirectory,sizeof(inventory.assetDirectory),"%s",argv[1]);
    std::fill(std::begin(inventory.slots),std::end(inventory.slots),255);
    inventory.slots[9]=10;inventory.slots[12]=14;inventory.counts[10]=1;inventory.counts[14]=1;inventory.counts[0x3B]=1;
    inventory.buttonItems[0]=0x3B;inventory.buttonItems[1]=6;inventory.buttonItems[2]=10;inventory.buttonItems[3]=14;
    inventory.counts[6]=inventory.counts[3]=inventory.counts[0x3F]=inventory.counts[0x40]=1;
    inventory.counts[132]=500;inventory.counts[118]=1;inventory.ammo[6]=10;inventory.ammo[3]=30;inventory.equipment=2<<20;
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> tris={{{64,10,64,128,10,64,128,10,128},0},{{64,10,64,128,10,128,64,10,128},0}};
    for(int x=10;x<=15;++x)for(int y=0;y<=6;++y)for(int z=10;z<=15;++z){auto b=TrianglePacket(tris,{x,y,z},epoch);link.WriteCollision(proto::kColTris,b.data(),unsigned(b.size()));}
    auto start=std::chrono::steady_clock::now(),readyStart=start;bool ready=false;unsigned events=0;long meshes=0;
    double avatarHeight[3]{};
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(180)) {
        link.Heartbeat();link.WriteSkyState(sky);link.WriteInventory(inventory);
        link.DrainRender([&](unsigned type,const uint8_t* data,unsigned bytes){
            if(type==proto::kRenScene||type==proto::kRenAvatar)meshes+=bytes;
            if(type!=proto::kRenAvatar||bytes<8||!ready)return;
            unsigned batches=0,vertices=0;std::memcpy(&batches,data,4);std::memcpy(&vertices,data+4,4);
            unsigned header=8+batches*16;if(!vertices||header>bytes||vertices>(bytes-header)/32)return;
            double low=1e10,high=-1e10;for(unsigned v=0;v<vertices;++v){float y;std::memcpy(&y,data+header+v*32+4,4);low=std::min(low,double(y));high=std::max(high,double(y));}
            auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-readyStart).count();
            if((inventory.revision==1&&seconds>3&&seconds<5)||(inventory.revision==2&&seconds>12&&seconds<17)||(inventory.revision==3&&seconds>20))avatarHeight[inventory.revision-1]=high-low;
        },8ull<<20);link.AcquireOverlayFrame();
        proto::McState mc{};link.ReadMcState(mc);proto::McEvent ev{};
        while(link.PopEvent(ev)){
            if(ev.type==proto::kEvZeldaItem){events++;std::cout<<"item event "<<ev.formId<<" flags "<<ev.flags<<std::endl;}
            if(ev.type==proto::kEvZeldaConsume&&ev.weapon>inventory.consumeAck){inventory.consumeAck=ev.weapon;if(inventory.ammo[ev.formId==6?6:3])--inventory.ammo[ev.formId==6?6:3];std::cout<<"ammo consumed for "<<ev.formId<<std::endl;}
        }
        if(!ready&&link.McAlive()&&(mc.flags&proto::kMcInWorld)&&mc.teleportAck==823){ready=true;readyStart=std::chrono::steady_clock::now();std::cout<<"Minecraft connected"<<std::endl;}
        if(ready){auto elapsed=std::chrono::steady_clock::now()-readyStart;
            double seconds=std::chrono::duration<double>(elapsed).count();
            if(seconds>=6 && seconds<7.5) {
                NativeVault path;path.Begin({0,0,0},{0,60,32},0,0,42);
                auto pose=path.At(std::min(1.0,(seconds-6)/0.7));
                sky.flags=proto::kSkyInGame|proto::kSkyNativePlayer|proto::kSkyMenuOpen|proto::kSkyVaulting;
                sky.posX=100+pose.x/40;sky.posY=10+pose.y/40;sky.posZ=100+pose.z/40;
            } else if(seconds>=7.5) {
                sky.flags=proto::kSkyInGame|proto::kSkyNativeCamera;
                sky.posX=100;sky.posY=10;sky.posZ=100;sky.teleportSeq=824;
            }
            if(elapsed>std::chrono::seconds(10)){sky.gameHour=13;inventory.age=1;inventory.buttonItems[3]=3;inventory.counts[10]=2;inventory.equipment=3<<20;inventory.revision=2;}
            if(elapsed>std::chrono::seconds(18)){sky.gameHour=14;inventory.age=0;inventory.session=902;inventory.counts[10]=1;inventory.revision=3;inventory.equipment=0;std::fill(inventory.buttonItems+1,inventory.buttonItems+4,255);}
            if(elapsed>std::chrono::seconds(25)){
                bool scaled=avatarHeight[0]>0&&std::abs(avatarHeight[1]/avatarHeight[0]-44.0/68.0)<0.01&&std::abs(avatarHeight[2]/avatarHeight[0]-1)<0.01;
                std::cout<<(scaled?"PASS":"FAIL")<<": exported avatar geometry age scale; adult="<<avatarHeight[0]<<", child="<<avatarHeight[1]<<", adult again="<<avatarHeight[2]<<std::endl;
                std::cout<<"DONE client item probe; events="<<events<<" mesh bytes="<<meshes<<std::endl;return scaled?0:1;}}
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    return 1;
}
