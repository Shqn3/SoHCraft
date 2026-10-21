#include "AnchorSession.h"
#include "CoopPolicy.h"
#include "CoopPlayer.h"
#include "Coordinates.h"
#include "soh/OTRGlobals.h"
#include <mutex>
namespace sohcraft {
namespace {std::mutex savePathMutex;std::filesystem::path coopSavePath;}
std::filesystem::path SaveDirectory() {
    std::lock_guard lock(savePathMutex);
    return coopSavePath.empty()?std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory("Save")):coopSavePath;
}
bool InCoopSave(){std::lock_guard lock(savePathMutex);return !coopSavePath.empty();}
}
extern "C" int SoHCraft_InCoopSave(void){return sohcraft::InCoopSave();}
#ifdef _WIN32
#include "Link.h"
#include "AutoLauncher.h"
#include "soh/SaveManager.h"
#include "soh/Network/Anchor/Anchor.h"
#include "soh/Network/Anchor/JsonConversions.hpp"
#include "soh/ResourceManagerHelpers.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Notification/Notification.h"
#include <deque>
#include <cmath>
extern "C" {
#include "functions.h"
#include "variables.h"
extern PlayState* gPlayState;
RandomizerGet RetrieveRandomizerGetFromItemID(ItemID itemID);
}
namespace sohcraft {
namespace {
std::string sessionKey;
std::uint32_t sessionEpoch=0,sessionRole=0,sessionClient=0,sessionNonce=0,failedEpoch=0;
std::mutex outgoingMutex;
std::deque<std::string> outgoing;
std::deque<json> pendingProgress;
std::string outgoingPose;
bool firstTeam=true,dirty=false;
std::uint64_t lastSave=0;
bool Loaded(){return gPlayState&&GameInteractor::IsSaveLoaded(true)&&gSaveContext.fileNum<=2&&GET_PLAYER(gPlayState);}
bool ProgressBusy(){
    return !Loaded() || gPlayState->msgCtx.msgLength || gPlayState->pauseCtx.state ||
        gPlayState->transitionTrigger || gPlayState->csCtx.state ||
        (GET_PLAYER(gPlayState)->stateFlags1&(PLAYER_STATE1_TALKING|PLAYER_STATE1_GETTING_ITEM|PLAYER_STATE1_IN_ITEM_CS));
}
void SaveCoop() {
    if(!InCoopSave()||!Loaded())return;
    auto scene=gPlayState->sceneNum;
    if(scene>=0&&scene<124){auto& flags=gSaveContext.sceneFlags[scene];
        flags.chest=gPlayState->actorCtx.flags.chest;flags.swch=gPlayState->actorCtx.flags.swch;
        flags.clear=gPlayState->actorCtx.flags.clear;flags.collect=gPlayState->actorCtx.flags.collect;}
    SaveManager::Instance->SaveFile(gSaveContext.fileNum);dirty=false;lastSave=GetTickCount64();
}
void StopSession(){
    if(!sessionRole)return;
    SaveManager::Instance->ThreadPoolWait();
    Anchor::Instance->EndSoHCraftTransport();sessionRole=0;sessionKey.clear();pendingProgress.clear();
    {std::lock_guard lock(outgoingMutex);outgoing.clear();outgoingPose.clear();}
    SaveCoop();
    // SaveDirectory deliberately stays isolated until SoH restarts. Returning to
    // a solo Minecraft world must never write the co-op context to a solo file.
}
bool Integer(const json& p,const char* field,int low,int high){
    return p.contains(field)&&p[field].is_number_integer()&&p[field].get<std::int64_t>()>=low&&p[field].get<std::int64_t>()<=high;
}
bool ValidPacket(const json& p){
    if(!p.is_object()||!p.contains("type")||!p["type"].is_string())return false;
    auto type=p["type"].get<std::string>();if(!AnchorSharedType(type))return false;
    if(type=="SET_FLAG"||type=="UNSET_FLAG"){
        if(!Integer(p,"sceneNum",0,SCENE_ID_MAX)||!Integer(p,"flagType",1,10)||!Integer(p,"flag",0,32767))return false;
        int scene=p["sceneNum"],kind=p["flagType"],flag=p["flag"];
        if(scene!=SCENE_ID_MAX)return kind<=4&&flag<(kind==FLAG_SCENE_SWITCH||kind==FLAG_SCENE_COLLECTIBLE?64:32);
        switch(kind){
            case FLAG_EVENT_CHECK_INF:return flag<14*16;
            case FLAG_ITEM_GET_INF:return flag<4*16;
            case FLAG_INF_TABLE:return flag<30*16;
            case FLAG_EVENT_INF:return flag<4*16;
            case FLAG_RANDOMIZER_INF:return IS_RANDO&&flag<RAND_INF_MAX;
            case FLAG_GS_TOKEN:return ((flag>>8)&31)<24;
            default:return false;
        }
    }
    if(type=="PLAYER_UPDATE")return ValidCoopPlayer(p);
    if(type=="GIVE_ITEM"){
        if(!Integer(p,"modId",0,1)||!Integer(p,"getItemId",1,p["modId"]==0?GI_MAX-1:RG_MAX-1))return false;
        if(p["modId"]==0||IS_RANDO)return true;
        // Vanilla songs, stones, medallions and the Master Sword live in table 1.
        // Table identity is distinct from an item's randomizer behavior.
        int reward=p["getItemId"];
        for(int item=ITEM_SONG_MINUET;item<=ITEM_ZORA_SAPPHIRE;++item)
            if(RetrieveRandomizerGetFromItemID(static_cast<ItemID>(item))==reward)return true;
        return RetrieveRandomizerGetFromItemID(ITEM_SWORD_MASTER)==reward;
    }
    if(type=="UPDATE_DUNGEON_ITEMS")return Integer(p,"mapIndex",0,19)&&Integer(p,"dungeonItems",0,7)&&Integer(p,"dungeonKeys",-1,127);
    if(type=="UPDATE_BEANS_COUNT")return Integer(p,"amount",0,10)&&Integer(p,"amountBought",0,10);
    if(type=="SET_CHECK_STATUS")return IS_RANDO&&Integer(p,"rc",0,RC_MAX-1)&&Integer(p,"status",0,5)&&p.contains("skipped")&&p["skipped"].is_boolean();
    if(type=="ENTRANCE_DISCOVERED")return IS_RANDO&&Integer(p,"entranceIndex",0,0x7fff);
    if(type=="UPDATE_TEAM_STATE"){
        if(sessionRole!=2||!p.contains("state"))return false;
        auto state=p["state"].get<SaveContext>();
        return state.ship.quest.id==gSaveContext.ship.quest.id&&state.healthCapacity>=0x30&&state.healthCapacity<=0x140;
    }
    if(type=="ALL_CLIENT_STATE")return p.contains("state")&&p["state"].is_array()&&p["state"].size()<=64;
    return true;
}
void QueuePacket(json packet){
    auto type=packet.value("type",std::string{});if(!AnchorSharedType(type))return;
    if(type=="UPDATE_CLIENT_STATE"){
        packet["state"]["sohcraftQuest"]=int(gSaveContext.ship.quest.id);
        packet["state"]["sohcraftAge"]=int(gSaveContext.linkAge);
    }
    if(type=="PLAYER_UPDATE"){
        packet["sohcraftSteve"]=CVarGetInteger("gMods.SoHCraft.Enabled",0)!=0;
        packet["sohcraftWorld"]=WorldId(0,gPlayState->sceneNum,LINK_IS_ADULT,ResourceMgr_IsSceneMasterQuest(gPlayState->sceneNum));
    }
    if(type=="UPDATE_TEAM_STATE"&&sessionRole==1&&Loaded()){
        packet["sohcraftMeet"]={{"entranceIndex",gSaveContext.entranceIndex},{"roomIndex",gPlayState->roomCtx.curRoom.num},
            {"posRot",GET_PLAYER(gPlayState)->actor.world},{"age",gSaveContext.linkAge}};
    }
    if(type!="UPDATE_CLIENT_STATE"&&type!="REQUEST_TEAM_STATE"&&type!="UPDATE_TEAM_STATE"&&type!="PLAYER_UPDATE")dirty=true;
    packet["sohcraftSession"]=sessionKey;
    packet["sohcraftNonce"]=sessionNonce;
    auto data=packet.dump();if(data.size()>262144)return;
    std::lock_guard lock(outgoingMutex);
    if(type=="PLAYER_UPDATE"){outgoingPose=std::move(data);return;}
    if(outgoing.size()<512)outgoing.push_back(std::move(data));
}
void RepairVanillaStones(){
    if(IS_RANDO)return;
    struct Reward {int flag,item,quest;};
    for(auto reward:{Reward{EVENTCHKINF_USED_DEKU_TREE_BLUE_WARP,ITEM_KOKIRI_EMERALD,QUEST_KOKIRI_EMERALD},
        Reward{EVENTCHKINF_USED_DODONGOS_CAVERN_BLUE_WARP,ITEM_GORON_RUBY,QUEST_GORON_RUBY},
        Reward{EVENTCHKINF_USED_JABU_JABUS_BELLY_BLUE_WARP,ITEM_ZORA_SAPPHIRE,QUEST_ZORA_SAPPHIRE}}){
        // Older releases shared the completed warp flag but discarded its reward.
        // Repair only stones earned through the vanilla warp; randomizer rewards differ.
        if(Flags_GetEventChkInf(reward.flag)&&!CHECK_QUEST_ITEM(reward.quest)){
            Item_Give(gPlayState,reward.item);dirty=true;
        }
    }
}
void ApplyProgressPacket(const json& packet){
    auto type=packet.value("type",std::string{});
                Anchor::Instance->OnIncomingJson(packet);Anchor::Instance->ProcessIncomingPacketQueue();
                if(type=="UPDATE_TEAM_STATE"){
                    dirty=true;
                    if(firstTeam&&packet.contains("sohcraftMeet")){
                        auto meet=packet["sohcraftMeet"];firstTeam=false;
                        if(Integer(meet,"entranceIndex",0,0x614)&&Integer(meet,"roomIndex",0,63)&&Integer(meet,"age",0,1)){
                            auto pos=meet["posRot"].get<PosRot>();
                            if(std::isfinite(pos.pos.x)&&std::isfinite(pos.pos.y)&&std::isfinite(pos.pos.z)){
                                gSaveContext.linkAge=meet["age"].get<s32>();meet["type"]="TELEPORT_TO";
                                Anchor::Instance->OnIncomingJson(meet);Anchor::Instance->ProcessIncomingPacketQueue();
                            }
                        }
                    }
                }else if(type!="ALL_CLIENT_STATE"&&type!="UPDATE_CLIENT_STATE"&&type!="REQUEST_TEAM_STATE"&&type!="PLAYER_UPDATE")dirty=true;
}
void BeginSession(const proto::CoopControl& control,const std::string& key){
    StopSession();SaveManager::Instance->ThreadPoolWait();
    auto seed=IS_RANDO?Rando::Context::GetInstance()->GetSeed():0;
    auto branch=std::to_string(int(gSaveContext.ship.quest.id))+"-"+std::to_string(seed);
    auto folder=launch::GameDirectory()/"CoopSaves"/key/branch;
    auto slot=gSaveContext.fileNum;
    bool existing=std::filesystem::exists(folder/("file"+std::to_string(slot+1)+".sav"));
    std::filesystem::create_directories(folder);
    for(const char* name:{"file1.sav","file2.sav","file3.sav","global.sav"}){
        auto original=launch::GameDirectory()/"Save"/name,copy=folder/name;
        if(std::string(name)=="file"+std::to_string(slot+1)+".sav")continue;
        if(std::filesystem::exists(original)&&!std::filesystem::exists(copy))std::filesystem::copy_file(original,copy);
    }
    {std::lock_guard lock(savePathMutex);coopSavePath=folder;}
    // Existing files are loaded through the original save loader; new branches
    // start with the currently loaded local save, entirely inside CoopSaves.
    if(existing){SaveManager::Instance->LoadFile(slot);gSaveContext.fileNum=slot;
        if(gPlayState->sceneNum>=0&&gPlayState->sceneNum<124){auto& flags=gSaveContext.sceneFlags[gPlayState->sceneNum];
            gPlayState->actorCtx.flags.chest=flags.chest;gPlayState->actorCtx.flags.swch=flags.swch;
            gPlayState->actorCtx.flags.clear=flags.clear;gPlayState->actorCtx.flags.collect=flags.collect;}
        gPlayState->nextEntranceIndex=gSaveContext.entranceIndex;gPlayState->transitionTrigger=TRANS_TRIGGER_START;
        gPlayState->transitionType=TRANS_TYPE_INSTANT;}
    sessionKey=key;sessionEpoch=control.epoch;sessionRole=control.role;sessionClient=control.clientId;sessionNonce=control.nonce;firstTeam=true;
    Anchor::Instance->BeginSoHCraftTransport(sessionClient,QueuePacket);
    SaveCoop();
    Notification::Emit({.message="Anchor co-op uses a separate save. Restart SoH to return to solo saves."});
}
}
void TickAnchorSession(Link& link){
    proto::CoopControl control{};
    if(!link.ReadCoopControl(control))return;
    if(!link.McAlive()||!control.role){StopSession();std::string ignored;while(link.ReadAnchor(ignored)){}link.WriteCoopStatus(control.epoch,0);return;}
    auto length=std::find(std::begin(control.key),std::end(control.key),'\0')-std::begin(control.key);
    std::string key(control.key,length);
    if(control.role>2||!control.clientId||!control.nonce||!ValidCoopKey(key)){link.WriteCoopStatus(control.epoch,3);return;}
    if(!Loaded()){link.WriteCoopStatus(control.epoch,1);return;}
    if(failedEpoch==control.epoch){link.WriteCoopStatus(control.epoch,3);return;}
    try {
        if(sessionEpoch!=control.epoch||sessionKey!=key||sessionRole!=control.role||sessionClient!=control.clientId||sessionNonce!=control.nonce)BeginSession(control,key);
        if(Anchor::Instance->sohcraftSaveRequested.exchange(false)&&sessionRole==1)Anchor::Instance->SendPacket_UpdateTeamState();
        std::string data;
        for(int budget=0;budget<64&&link.ReadAnchor(data);++budget){
            try {auto packet=json::parse(data);
                if(packet.value("sohcraftSession",std::string{})!=sessionKey||packet.value("sohcraftNonce",0u)!=sessionNonce||!ValidPacket(packet))continue;
                auto type=packet.value("type",std::string{});
                if(CoopProgressPacket(type)){
                    if(pendingProgress.size()>=512)throw std::runtime_error("Native progress queue is full");
                    pendingProgress.push_back(std::move(packet));
                }else ApplyProgressPacket(packet);
            }catch(const std::exception& e){SPDLOG_WARN("SoHCraft Anchor rejected packet: {}",e.what());}
        }
        // Native actors own the flags they consult until their local dialogue,
        // item exchange or cutscene ends. Keep ordered team updates pending.
        while(!pendingProgress.empty()&&!ProgressBusy()){
            auto packet=std::move(pendingProgress.front());pendingProgress.pop_front();
            ApplyProgressPacket(packet);
        }
        RepairVanillaStones();
        {std::lock_guard lock(outgoingMutex);for(int i=0;i<64&&!outgoing.empty()&&link.WriteAnchor(outgoing.front());++i)outgoing.pop_front();
            if(outgoing.empty()&&!outgoingPose.empty()&&link.WriteAnchor(outgoingPose))outgoingPose.clear();}
        if(dirty&&!ProgressBusy()&&GetTickCount64()-lastSave>2000)SaveCoop();
        link.WriteCoopStatus(control.epoch,2);
    }catch(const std::exception& e){failedEpoch=control.epoch;StopSession();link.WriteCoopStatus(control.epoch,3);SPDLOG_ERROR("SoHCraft Anchor session failed: {}",e.what());}
}
}
#else
namespace sohcraft {void TickAnchorSession(Link&) {}}
#endif
