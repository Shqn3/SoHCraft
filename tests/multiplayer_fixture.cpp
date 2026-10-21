#include "Link.h"
#include "Collision.h"
#include "SharedHealth.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <algorithm>
using namespace sohcraft;
int main(int argc,char**argv){
 bool guest=argc>1&&std::string(argv[1])=="guest";
 auto&link=Link::Get();if(!link.Create())return 3;
 proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;sky.collisionEpoch=1;sky.teleportSeq=1;
 sky.posX=guest?1003:1000;sky.posY=20;sky.posZ=1000;sky.viewportW=640;sky.viewportH=360;sky.gameHour=12;
 SharedHealth health;health.Begin(guest?1:0);if(guest)health.Begin(1);
 int hp=guest?80:48,capacity=hp;health.Export(hp,capacity,sky);
 proto::InventoryState inv{};inv.flags=1;inv.session=health.session;inv.revision=1;inv.age=guest?1:0;inv.magic=48;
 std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argc>2?argv[2]:"");
 std::fill(std::begin(inv.slots),std::end(inv.slots),255);std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
 int sword=guest?0x3B:0x3C;inv.counts[sword]=1;inv.counts[3]=1;inv.counts[10]=1;inv.counts[2]=1;
 inv.slots[2]=2;inv.slots[3]=3;inv.slots[9]=10;inv.ammo[3]=1;inv.ammo[2]=5;
 inv.buttonItems[0]=sword;inv.buttonItems[1]=3;inv.buttonItems[2]=10;inv.buttonItems[3]=2;
 unsigned epoch=1;link.WriteCollision(proto::kColClear,&epoch,4);
 float wall=guest?1006:1008;
 std::vector<proto::ColTri> tris={
 {{990,20,990,1010,20,990,1010,20,1010},0},{{990,20,990,1010,20,1010,990,20,1010},0},
 {{990,20,wall,1010,20,wall,1010,24,wall},proto::kTriHookable},{{990,20,wall,1010,24,wall,990,24,wall},proto::kTriHookable}};
 for(int x=123;x<=126;x++)for(int z=123;z<=126;z++)for(int y=2;y<=3;y++){
  auto packet=TrianglePacket(tris,{x,y,z},epoch);link.WriteCollision(proto::kColTris,packet.data(),unsigned(packet.size()));
 }
 proto::ActorRecord actor{};actor.formId=0x100200;actor.flags=proto::kActorAttackable|proto::kActorHostile;
 actor.x=guest?1004:1001;actor.y=20;actor.z=1002;actor.width=0.8;actor.height=1.8;actor.healthFrac=1;actor.level=1;
 std::snprintf(actor.name,sizeof(actor.name),"%s",guest?"Guest private NPC":"Host private NPC");
 auto start=std::chrono::steady_clock::now();bool ready=false;unsigned selected=sword;
 while(std::chrono::steady_clock::now()-start<std::chrono::seconds(300)){
  link.Heartbeat();proto::McState mc{};link.ReadMcState(mc);
  if(link.McAlive()&&(mc.flags&proto::kMcInWorld)){
   if(!ready){ready=true;std::cout<<"READY "<<(guest?"guest":"host")<<std::endl;}
   hp=health.Import(hp,capacity,mc);health.Export(hp,capacity,sky);
  }
  proto::McEvent ev{};while(link.PopEvent(ev)){
   std::cout<<"EVENT "<<ev.type<<" id="<<ev.formId<<" flags="<<ev.flags<<" extra="<<ev.weapon<<std::endl;
   if(ev.type==proto::kEvZeldaConsume){if(inv.ammo[3])inv.ammo[3]--;inv.consumeAck=ev.weapon;inv.revision++;}
   if(ev.type==proto::kEvZeldaSpin)link.PushInput(proto::kInSpinResult,ev.formId,ev.flags);
  }
  link.WriteSkyState(sky);link.WriteInventory(inv);link.WriteActors(&actor,1);
  link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
 }
 return 0;
}

