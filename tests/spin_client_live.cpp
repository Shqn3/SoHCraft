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
    sky.viewportW=960;sky.viewportH=540;sky.gameHour=0;sky.yaw=0;
    SharedHealth health;health.Begin(0);health.Export(48,48,sky);
    proto::InventoryState inv{};inv.flags=1;inv.session=health.session;inv.revision=1;inv.dungeon=1;
    std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argv[1]);
    std::fill(std::begin(inv.slots),std::end(inv.slots),255);
    std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
    inv.counts[60]=1;inv.buttonItems[0]=60;inv.counts[63]=1;inv.equipment=2u<<20;
    inv.slots[2]=2;inv.counts[2]=10;inv.buttonItems[1]=2;
    unsigned requests[6]{};unsigned nativeHits=0;bool guard=false;
    proto::ActorRecord target{};target.formId=77;target.flags=proto::kActorAttackable;target.x=1000;target.y=20;target.z=996;target.width=.5;target.height=1;
    unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
    std::vector<proto::ColTri> floor={{{968,20,968,1032,20,968,1032,20,1032},0},{{968,20,968,1032,20,1032,968,20,1032},0}};
    for(int x=121;x<130;++x)for(int y=1;y<4;++y)for(int z=121;z<130;++z){auto bytes=TrianglePacket(floor,{x,y,z},epoch);link.WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()));}
    auto start=std::chrono::steady_clock::now(),readyStart=start;bool ready=false;
    while(std::chrono::steady_clock::now()-start<std::chrono::seconds(150)) {
        link.Heartbeat();link.WriteSkyState(sky);link.WriteInventory(inv);
        link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
        proto::McState mc{};link.ReadMcState(mc);proto::McEvent ev{};while(link.PopEvent(ev)){
            if(ev.type==proto::kEvZeldaSpin){int i=inv.dungeon-1;++requests[i];unsigned expected=i==1?2:3;
                bool valid=i>=1&&i<=3&&ev.flags==expected&&ev.weapon==60&&ev.formId>0;
                std::cout<<(valid?"PASS ":"FAIL ")<<"measured actual Minecraft charge phase "<<inv.dungeon<<" level="<<ev.flags<<std::endl;
                link.PushInput(proto::kInSpinResult,std::uint16_t(ev.formId),i==3?1:ev.flags);
            }
            if(ev.type==proto::kEvHitActor)++nativeHits;
        }
        link.WriteActors(&target,1);if(mc.flags&proto::kMcBlocking)guard=true;
        if(!ready && link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==sky.teleportSeq) {
            ready=true;readyStart=std::chrono::steady_clock::now();std::cout<<"Minecraft connected"<<std::endl;
        }
        if(ready) {
            auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-readyStart).count();
            int phase=std::min(6,1+int(sec/7));
            if(phase!=inv.dungeon){inv.dungeon=phase;++inv.revision;}
            if(sec>43){bool ok=nativeHits==0&&guard;
                for(int i=0;i<6;i++){bool valid=requests[i]==(i>=1&&i<=3?1u:0u);ok&=valid;std::cout<<(valid?"PASS ":"FAIL ")<<"one release, tap/switch/shield cancellation phase "<<i+1<<" requests="<<requests[i]<<std::endl;}
                std::cout<<(nativeHits==0?"PASS ":"FAIL ")<<"no duplicate native proxy hit events; hits="<<nativeHits<<std::endl;
                std::cout<<(guard?"PASS ":"FAIL ")<<"actual Minecraft shield still blocks during charge cancellation"<<std::endl;
                std::cout<<(ok?"PASS DONE":"FAIL")<<" actual Minecraft spin host"<<std::endl;return ok?0:1;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr<<"FAIL Minecraft enemy probe timeout\n";return 1;
}
