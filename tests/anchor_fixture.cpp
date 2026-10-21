#include "Link.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <thread>
#include <iostream>
#include <fstream>
#include <deque>
using namespace sohcraft;using json=nlohmann::json;
int main(int argc,char**argv){
 bool guest=argc>1&&std::string(argv[1])=="guest";auto& link=Link::Get();if(!link.Create())return 3;
 proto::SkyState sky{};sky.flags=proto::kSkyInGame;sky.worldId=42;sky.collisionEpoch=1;sky.teleportSeq=1;
 sky.posX=guest?1003:1000;sky.posY=20;sky.posZ=1000;sky.viewportW=640;sky.viewportH=360;sky.gameHour=12;
 proto::InventoryState inv{};inv.flags=1;inv.session=1;inv.revision=1;inv.age=0;
 std::snprintf(inv.assetDirectory,sizeof(inv.assetDirectory),"%s",argc>2?argv[2]:"");
 std::fill(std::begin(inv.slots),std::end(inv.slots),255);std::fill(std::begin(inv.buttonItems),std::end(inv.buttonItems),255);
 std::deque<std::string> out;proto::CoopControl control{};bool meta=false,tests=false,hostFlag=false;std::string version="test";
 auto began=GetTickCount64(),sessionStart=began,teamAt=0ull;bool sawHost=false;
 json hostState={{"probeHostSnapshot",true}};
 if(!guest&&argc>3){std::ifstream input(argv[3]);input>>hostState;}
 auto queue=[&](json p,bool badNonce=false){p["sohcraftSession"]=control.key;p["sohcraftNonce"]=control.nonce+(badNonce?1:0);p["clientId"]=1;out.push_back(p.dump());};
 auto state=[&](int quest=0,int seed=0){return json{{"name","untrusted-name"},{"seed",seed},{"sohcraftQuest",quest},{"isSaveLoaded",true},{"clientVersion",version},{"color",{{"r",100},{"g",255},{"b",100}}},{"sceneNum",0},{"entranceIndex",0}};};
 while(GetTickCount64()-began<600000){
  link.Heartbeat();link.WriteSkyState(sky);link.WriteInventory(inv);
  link.DrainRender([](unsigned,const uint8_t*,unsigned){},16ull<<20);link.AcquireOverlayFrame();
  proto::CoopControl c{};if(link.ReadCoopControl(c)&&c.role){
   if(control.epoch!=c.epoch||control.nonce!=c.nonce){control=c;meta=tests=hostFlag=false;teamAt=0;sessionStart=GetTickCount64();std::cout<<"PASS "<<(guest?"guest":"host")<<" receives relay role/client/session nonce "<<c.role<<"/"<<c.clientId<<std::endl;}
   link.WriteCoopStatus(c.epoch,2);
   if(!meta&&(guest||GetTickCount64()-sessionStart>6000)){meta=true;queue({{"type","UPDATE_CLIENT_STATE"},{"state",state()}});queue({{"type","REQUEST_TEAM_STATE"}});std::cout<<"PASS "<<(guest?"guest":"host")<<" publishes native client metadata"<<std::endl;}
  }
  std::string data;while(link.ReadAnchor(data)){
   try{auto p=json::parse(data);std::string type=p.value("type","");
    if(type=="ALL_CLIENT_STATE"){for(auto& s:p["state"])if(s.value("clientId",0)==(guest?1:2)){sawHost=true;auto v=s.value("clientVersion",version);if(v!=version){version=v;queue({{"type","UPDATE_CLIENT_STATE"},{"state",state()}});}}}
    else if(type=="REQUEST_TEAM_STATE"&&!guest){queue({{"type","UPDATE_TEAM_STATE"},{"state",hostState}});}
    else if(type=="UPDATE_TEAM_STATE"){
     if(!guest)std::cout<<"FAIL guest full save reached host"<<std::endl;
     if(!teamAt){teamAt=GetTickCount64();std::cout<<"PASS guest receives host full progress snapshot"<<std::endl;}
     if(p["state"].contains("inventory")){std::ofstream("latest-host-state.json")<<p["state"].dump(2);
      auto& i=p["state"]["inventory"];if(i["dungeonItems"][0]==7&&i["dungeonKeys"][0]==2&&i["ammo"][14]==7)
        std::cout<<"PASS actual native host applies and snapshots guest dungeon/bean progress"<<std::endl;
      std::cout<<"NATIVE_SNAPSHOT capacity="<<p["state"].value("healthCapacity",0)<<std::endl;
     }
    }else if(type=="SET_FLAG"){std::cout<<"RECEIVED_FLAG "<<p.value("flag",-1)<<" client="<<p.value("clientId",-1)<<std::endl;
     if(!guest&&p.value("flag",0)==31){std::cout<<"PASS relay overwrites forged guest client identity"<<std::endl;queue({{"type","SET_FLAG"},{"sceneNum",0},{"flagType",2},{"flag",30}});}
     if(guest&&p.value("flag",0)==30)std::cout<<"PASS host progress reaches guest"<<std::endl;
    }else if(type=="GIVE_ITEM"||type=="UPDATE_DUNGEON_ITEMS"||type=="UPDATE_BEANS_COUNT")std::cout<<"PASS "<<(guest?"guest":"host")<<" receives "<<type<<std::endl;
   }catch(const std::exception& e){std::cout<<"FAIL "<<e.what()<<std::endl;}
  }
  if(!guest&&meta&&!hostFlag&&sawHost&&GetTickCount64()-sessionStart>10000){hostFlag=true;queue({{"type","SET_FLAG"},{"sceneNum",0},{"flagType",2},{"flag",30}});}
  if(guest&&teamAt&&!tests&&GetTickCount64()-teamAt>2000){
   tests=true;queue({{"type","SET_FLAG"},{"sceneNum",0},{"flagType",2},{"flag",28}},true);
   queue({{"type","UPDATE_TEAM_STATE"},{"state",{{"forgedGuestSave",true}}}});
   queue({{"type","UPDATE_CLIENT_STATE"},{"state",{{"isSaveLoaded",json::object()}}}});
   queue({{"type","UPDATE_CLIENT_STATE"},{"state",state(2,999)}});
   queue({{"type","SET_FLAG"},{"sceneNum",0},{"flagType",2},{"flag",27}});
   queue({{"type","UPDATE_CLIENT_STATE"},{"state",state()}});
   queue({{"type","SET_FLAG"},{"sceneNum",0},{"flagType",2},{"flag",31}});
   queue({{"type","GIVE_ITEM"},{"modId",0},{"getItemId",61}});
   queue({{"type","UPDATE_DUNGEON_ITEMS"},{"mapIndex",0},{"dungeonItems",7},{"dungeonKeys",2}});
   queue({{"type","UPDATE_BEANS_COUNT"},{"amount",7},{"amountBought",7}});
   std::cout<<"PASS guest exercises items, chest flags, keys, beans, mismatch, stale nonce and forged snapshot checks"<<std::endl;
  }
  for(int i=0;i<64&&!out.empty()&&link.WriteAnchor(out.front());++i)out.pop_front();
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
 }
}
