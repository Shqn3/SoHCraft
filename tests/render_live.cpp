#include "Link.h"
#include "Collision.h"
#include <iostream>
#include <chrono>
#include <thread>
#include <cstring>
#include <cmath>
#include <limits>
#include <fstream>
using namespace sohcraft;
using Clock=std::chrono::steady_clock;
int main(int argc,char** argv) {
    // Optional SDL scancode accommodates a test instance's existing key binding.
    unsigned perspectiveKey=argc>1 ? unsigned(std::stoul(argv[1])) : 62;
    std::ofstream capture;
    if(argc>2 && argv[2][0]) capture.open(argv[2],std::ios::binary);
    unsigned inventoryKey=argc>3 ? unsigned(std::stoul(argv[3])) : 8;
    bool capturedAvatar=false,capturedScene=false;
    auto& link=Link::Get();if(!link.Create()) return 2;
    proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;
    sky.posX=100;sky.posY=10;sky.posZ=100;sky.teleportSeq=123;sky.collisionEpoch=1;
    sky.viewportW=960;sky.viewportH=540;sky.gameHour=12;
    auto terrain=[&] {
        auto e=sky.collisionEpoch;link.WriteCollision(proto::kColClear,&e,4);
        std::vector<proto::ColTri> triangles={{{64,10,64,128,10,64,128,10,128},0},{{64,10,64,128,10,128,64,10,128},0}};
        for(int x=10;x<=15;++x)for(int y=0;y<=2;++y)for(int z=10;z<=15;++z) {
            auto bytes=TrianglePacket(triangles,{x,y,z},e);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));
        }
    };
    auto key=[&](unsigned sc){link.PushInput(proto::kInKey,sc,1);link.PushInput(proto::kInKey,sc,0);};
    auto command=[&](std::string text){key(56);std::this_thread::sleep_for(std::chrono::milliseconds(300));
        for(char ch:text.substr(1))link.PushInput(proto::kInText,0,ch);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));key(40);
    };
    terrain();
    unsigned atlas=0,textures=0,sections=0,avatars=0,scenes=0,phase=0,previousAtlas=0,previousTextures=0,previousSections=0;
    unsigned avStart=0,sceneStart=0,lastAvatarVertices=0;double sceneMinY=std::numeric_limits<double>::infinity();
    unsigned overlayFrames=0,overlayStart=0;
    auto start=Clock::now(),phaseStart=start;
    auto readySince=start;bool wasReady=false;
    auto elapsed=[&]{return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-phaseStart).count();};
    while(Clock::now()-start<std::chrono::seconds(180)) {
        auto next=Clock::now()+std::chrono::microseconds(16667);
        link.Heartbeat();link.WriteSkyState(sky);
        if(link.AcquireOverlayFrame())++overlayFrames;
        link.DrainRender([&](unsigned t,const std::uint8_t* data,unsigned n){
            bool dynamicSample=phase==2 && elapsed()>2000 &&
                ((t==proto::kRenAvatar && !capturedAvatar) || (t==proto::kRenScene && !capturedScene));
            if(capture && (t==proto::kRenAtlas || t==proto::kRenTexture || dynamicSample)) {
                capture.write(reinterpret_cast<const char*>(&t),4);capture.write(reinterpret_cast<const char*>(&n),4);
                capture.write(reinterpret_cast<const char*>(data),n);
                if(dynamicSample){if(t==proto::kRenAvatar)capturedAvatar=true;else capturedScene=true;}
            }
            if(t==proto::kRenAtlas)++atlas;if(t==proto::kRenTexture)++textures;
            if(t==proto::kRenSection && n>=sizeof(proto::RenSection)){proto::RenSection h;std::memcpy(&h,data,sizeof(h));if(h.vertexCount)++sections;}
            if(t==proto::kRenAvatar && n>=sizeof(proto::RenAvatar)){proto::RenAvatar h;std::memcpy(&h,data,sizeof(h));lastAvatarVertices=h.vertexCount;if(h.vertexCount)++avatars;}
            if(t==proto::kRenScene && n>=sizeof(proto::RenScene)){
                proto::RenScene h;std::memcpy(&h,data,sizeof(h));
                if(h.vertexCount && sizeof(h)+std::uint64_t(h.batchCount)*sizeof(proto::RenBatch)+std::uint64_t(h.vertexCount)*sizeof(proto::RenVertex)==n){
                    ++scenes;sceneMinY=std::numeric_limits<double>::infinity();
                    for(unsigned i=0;i<h.vertexCount;++i){proto::RenVertex v;std::memcpy(&v,data+sizeof(h)+h.batchCount*sizeof(proto::RenBatch)+i*sizeof(v),sizeof(v));sceneMinY=std::min(sceneMinY,h.originY+v.y);}
                }
            }
        },8ull<<20);
        proto::McState mc{};link.ReadMcState(mc);
        bool ready=link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq;
        if(ready && !wasReady) readySince=Clock::now();wasReady=ready;
        if(phase==0 && ready && atlas && Clock::now()-readySince>std::chrono::seconds(2)){command("/kill @e[type=minecraft:item]");command("/setblock 102 10 102 minecraft:stone");if(!mc.cameraMode)key(perspectiveKey);phase=1;phaseStart=Clock::now();}
        else if(phase==1 && elapsed()>1500 && avatars && sections){
            sceneStart=scenes;command("/summon minecraft:item 104 11 104 {Item:{id:\"minecraft:diamond\",count:1}}");phase=2;phaseStart=Clock::now();}
        else if(phase==2 && elapsed()>3000 && scenes>sceneStart){
            if(!std::isfinite(sceneMinY) || sceneMinY<9.8 || sceneMinY>10.8){std::cout<<"FAILED: dropped item did not settle on ground; mesh min y="<<sceneMinY<<std::endl;return 1;}
            std::cout<<"Dropped item landed and produced captured scene triangles; mesh min y="<<sceneMinY<<std::endl;
            command("/particle minecraft:flame 103 11 103 0.3 0.3 0.3 0 200 force");avStart=avatars;sceneStart=scenes;phase=3;phaseStart=Clock::now();}
        else if(phase==3 && elapsed()>2200){
            auto av=avatars-avStart,sc=scenes-sceneStart;
            std::cout<<"2.2 second capture: avatar="<<av<<" scene="<<sc<<std::endl;
            if(av<55 || sc<55){std::cout<<"FAILED: captures remained near 20 Hz"<<std::endl;return 1;}
            previousAtlas=atlas;previousTextures=textures;previousSections=sections;
            sky.flags=proto::kSkyInGame|proto::kSkyMenuOpen|proto::kSkyLoading;phase=4;phaseStart=Clock::now();}
        else if(phase==4 && elapsed()>1000){sky.worldId=43;++sky.collisionEpoch;++sky.teleportSeq;terrain();sky.flags=proto::kSkyInGame;phase=5;phaseStart=Clock::now();}
        else if(phase==5 && elapsed()>1500 && ready && atlas>previousAtlas && textures>previousTextures && sections>previousSections){
            std::cout<<"New area: atlas, character textures and placed block resent"<<std::endl;
            previousAtlas=atlas;previousTextures=textures;previousSections=sections;
            sky.flags=proto::kSkyInGame|proto::kSkyMenuOpen|proto::kSkyLoading;phase=6;phaseStart=Clock::now();}
        else if(phase==6 && elapsed()>500){sky.worldId=42;++sky.collisionEpoch;++sky.teleportSeq;terrain();sky.flags=proto::kSkyInGame;phase=7;phaseStart=Clock::now();}
        else if(phase==7 && elapsed()>1500 && ready && atlas>previousAtlas && textures>previousTextures && sections>previousSections){
            if(!std::isfinite(sceneMinY) || sceneMinY<9.8){std::cout<<"FAILED: item fell through loading-screen collision reset"<<std::endl;return 1;}
            std::cout<<"Dropped item persistence, display-rate exports and scene resets passed"<<std::endl;
            key(perspectiveKey);phase=8;phaseStart=Clock::now();}
        else if(phase==8 && elapsed()>500){
            if(mc.cameraMode!=0){key(perspectiveKey);phaseStart=Clock::now();}
            else {sky.flags=proto::kSkyInGame|proto::kSkyNativeCamera;avStart=avatars;overlayStart=overlayFrames;phase=9;phaseStart=Clock::now();}}
        else if(phase==9 && elapsed()>1200){
            if(mc.cameraMode!=0 || avatars-avStart<10){std::cout<<"FAILED: fixed view did not force the first-person avatar export"<<std::endl;return 1;}
            std::cout<<"Fixed Zelda view captured "<<avatars-avStart<<" avatar poses while Minecraft stayed in first person"<<std::endl;
            if(overlayFrames-overlayStart>2){std::cout<<"FAILED: fixed view still captured unused HUD frames"<<std::endl;return 1;}
            key(inventoryKey);overlayStart=overlayFrames;phase=15;phaseStart=Clock::now();}
        else if(phase==15 && elapsed()>1200){
            if(!(mc.flags&proto::kMcScreenOpen) || overlayFrames-overlayStart<3){std::cout<<"FAILED: fixed view inventory overlay did not resume"<<std::endl;return 1;}
            key(inventoryKey);phase=16;phaseStart=Clock::now();}
        else if(phase==16 && elapsed()>800){
            if(mc.flags&proto::kMcScreenOpen){std::cout<<"FAILED: fixed view inventory did not close"<<std::endl;return 1;}
            std::cout<<"Fixed view skipped unused HUD readbacks and resumed capture for inventory"<<std::endl;
            sky.flags|=proto::kSkyNativePlayer|proto::kSkyMenuOpen;++sky.teleportSeq;
            sky.posX=103;sky.posZ=99;sky.yaw=90;avStart=avatars;phase=10;phaseStart=Clock::now();}
        else if(phase==10 && elapsed()>1800 && ready){
            if(std::abs(mc.x-sky.posX)>0.02 || std::abs(mc.y-sky.posY)>0.02 || std::abs(mc.z-sky.posZ)>0.02 || avatars-avStart<10){
                std::cout<<"FAILED: native-control skin did not follow Zelda's pose: "<<mc.x<<","<<mc.y<<","<<mc.z<<std::endl;return 1;}
            // A second native step tests ongoing mirroring, not just the initial teleport.
            sky.posX=105;sky.posZ=97;sky.yaw=180;phase=11;phaseStart=Clock::now();}
        else if(phase==11 && elapsed()>1200){
            if(std::abs(mc.x-sky.posX)>0.02 || std::abs(mc.z-sky.posZ)>0.02 || std::abs(mc.yaw-sky.yaw)>0.02){
                std::cout<<"FAILED: native-control skin stopped following movement/turning"<<std::endl;return 1;}
            std::cout<<"Zelda-control avatar followed two native poses and turns without another teleport"<<std::endl;
            sky.flags=proto::kSkyInGame;++sky.teleportSeq;phase=12;phaseStart=Clock::now();}
        else if(phase==12 && elapsed()>1200 && ready){
            if(mc.cameraMode!=0 || lastAvatarVertices!=0){std::cout<<"FAILED: first-person avatar remained visible outside a fixed view"<<std::endl;return 1;}
            std::cout<<"PASS: fixed-view first-person avatar, native pose mirroring and normal camera restoration; dropped item landing/persistence, display-rate exports and scene resets"<<std::endl;return 0;}
        std::this_thread::sleep_until(next);
    }
    std::cout<<"FAILED: timed out at phase "<<phase<<" atlas="<<atlas<<" textures="<<textures<<" sections="<<sections<<" avatars="<<avatars<<" scenes="<<scenes<<std::endl;return 1;
}
