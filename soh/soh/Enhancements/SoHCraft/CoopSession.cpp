#include "CoopSession.h"
#include "CoopPolicy.h"
#include "soh/OTRGlobals.h"
#include <ship/Context.h>
#include "soh/Enhancements/randomizer/SeedContext.h"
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
#include "soh/Network/ZeldaOnline/ZeldaOnlineClient.hpp"
#include "soh/Network/ZeldaOnline/ZeldaOnlineRoomWindow.hpp"
#include "soh/Network/ZeldaOnline/Packet.hpp"
#include "soh/Network/ZeldaOnline/PacketTypes.hpp"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Notification/Notification.h"
#include <winsock2.h>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
extern "C" {
#include "functions.h"
#include "variables.h"
extern PlayState* gPlayState;
}

namespace ZeldaOnline {
// The party window's own actions (create, invite, accept), driven by the Minecraft session instead of clicks.
struct SoHCraftOnlineAccess {
    static ZeldaOnlineClient* C(){return ZeldaOnlineClient::Instance;}
    static ZeldaOnlineRoomWindow* W(){return ZeldaOnlineRoomWindow::Instance;}
    static bool Ready(){return C()&&W();}
    static bool Connected(){return Ready()&&C()->isConnected;}
    static bool HasParty(){return Ready()&&W()->m_hasParty;}
    static bool IsAdmin(){return Ready()&&W()->m_partyAdmin;}
    static bool StoryCoop(){return Ready()&&W()->m_partySettings.storyCoop;}
    static bool SendParty(bool story,const std::string& code,bool create){
        PartySettings settings=W()->m_partySettings;
        settings.storyCoop=story;
        if(story)settings.storyCode=code;
        else settings.shareAmmoRupeesHp=false;
        W()->m_partySettings=settings;C()->SetPartySettings(settings);
        return C()->WritePacket(newPacket(create?CLIENT_PACKET_PARTY_CREATE:CLIENT_PACKET_UPDATE_PARTY_SETTINGS)
                                << C()->BuildPartySettingsJSON(settings));
    }
    static void Invite(std::map<uint32_t,uint64_t>& invited,uint64_t now){
        for(auto& player:W()->m_players){
            if(player.isInParty){invited.erase(player.networkID);continue;}
            auto it=invited.find(player.networkID);
            if(it!=invited.end()&&now-it->second<10000)continue;
            C()->WritePacket(newPacket(CLIENT_PACKET_PARTY_INVITE)<<PackedUInt2((uint16_t)player.networkID));
            invited[player.networkID]=now;
        }
    }
    static bool AcceptInvite(){
        for(auto& player:W()->m_players)if(player.pendingInvitePartyID!=0)
            return C()->WritePacket(newPacket(CLIENT_PACKET_PARTY_JOIN)
                                    << PackedUInt2((uint16_t)player.networkID) << PackedUInt4(player.pendingInvitePartyID));
        return false;
    }
};
}

namespace sohcraft {
namespace {
using Online=ZeldaOnline::SoHCraftOnlineAccess;
struct Session {std::string key;std::uint32_t role=0,port=0,epoch=0,mode=0;};
Session active;
std::uint32_t failedEpoch=0,state=proto::kCoopIdle;
std::uint64_t lastPartyRequest=0,lastSettingsRequest=0;
std::map<uint32_t,uint64_t> invited;
std::vector<std::string> steveNames;
std::string nickname;

bool Loaded(){return gPlayState&&GameInteractor::IsSaveLoaded(true)&&gSaveContext.fileNum<=2&&GET_PLAYER(gPlayState);}

// OOTServer runs next to the host's game. Its stdin is our pipe: closing it (or this process
// exiting) stops the server through its clean path, which writes the Story Co-op team saves.
class HostServer {
public:
    std::uint32_t Port() const {return port;}
    bool Start() {
        Stop();
        auto dir=launch::GameDirectory()/"OOTServer";auto exe=dir/"OOTServer.exe";
        if(!std::filesystem::exists(exe))throw std::runtime_error("OOTServer.exe is missing from "+launch::Utf8(dir));
        port=FreeLoopbackPort();if(!port)throw std::runtime_error("no free local port for OOTServer");
        SECURITY_ATTRIBUTES inherit{sizeof(inherit),nullptr,TRUE};
        HANDLE stdinRead=nullptr;
        if(!CreatePipe(&stdinRead,&stdinWrite,&inherit,0))throw std::runtime_error("could not create the OOTServer pipe");
        SetHandleInformation(stdinWrite,HANDLE_FLAG_INHERIT,0);
        HANDLE log=CreateFileW((dir/"OOTServer.log").c_str(),GENERIC_WRITE,FILE_SHARE_READ,&inherit,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        STARTUPINFOW startup{};startup.cb=sizeof(startup);startup.dwFlags=STARTF_USESTDHANDLES;
        startup.hStdInput=stdinRead;startup.hStdOutput=log;startup.hStdError=log;
        auto command=launch::Command(exe,{L"--port",std::to_wstring(port),L"--loopback",L"--stop-on-stdin-eof"});
        PROCESS_INFORMATION info{};
        bool ok=CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,dir.c_str(),&startup,&info);
        CloseHandle(stdinRead);if(log!=INVALID_HANDLE_VALUE)CloseHandle(log);
        if(!ok){CloseHandle(stdinWrite);stdinWrite=nullptr;port=0;throw std::runtime_error("OOTServer.exe could not start");}
        CloseHandle(info.hThread);process=info.hProcess;
        SPDLOG_INFO("SoHCraft: OOTServer started on 127.0.0.1:{}",port);
        return true;
    }
    void Stop() {
        if(stdinWrite){CloseHandle(stdinWrite);stdinWrite=nullptr;}
        if(process){
            if(WaitForSingleObject(process,5000)!=WAIT_OBJECT_0){TerminateProcess(process,1);SPDLOG_WARN("SoHCraft: OOTServer did not stop in time");}
            CloseHandle(process);process=nullptr;
        }
        port=0;
    }
    bool Running() const {return process&&WaitForSingleObject(process,0)==WAIT_TIMEOUT;}
private:
    static std::uint32_t FreeLoopbackPort() {
        WSADATA data;if(WSAStartup(MAKEWORD(2,2),&data))return 0;
        std::uint32_t result=0;SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(s!=INVALID_SOCKET){
            sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
            int size=sizeof(address);
            if(!bind(s,reinterpret_cast<sockaddr*>(&address),size)&&!getsockname(s,reinterpret_cast<sockaddr*>(&address),&size))
                result=ntohs(address.sin_port);
            closesocket(s);
        }
        WSACleanup();return result;
    }
    HANDLE process=nullptr,stdinWrite=nullptr;
    std::uint32_t port=0;
} hostServer;

void SaveCoop() {
    if(!InCoopSave()||!Loaded())return;
    auto scene=gPlayState->sceneNum;
    if(scene>=0&&scene<124){auto& flags=gSaveContext.sceneFlags[scene];
        flags.chest=gPlayState->actorCtx.flags.chest;flags.swch=gPlayState->actorCtx.flags.swch;
        flags.clear=gPlayState->actorCtx.flags.clear;flags.collect=gPlayState->actorCtx.flags.collect;}
    SaveManager::Instance->SaveFile(gSaveContext.fileNum);
}
void StopSession(){
    if(!active.role)return;
    SaveManager::Instance->ThreadPoolWait();
    if(Online::C())Online::C()->Disconnect();
    _putenv_s("OOT_SERVER","");
    hostServer.Stop();
    SaveCoop();
    active={};invited.clear();state=proto::kCoopIdle;
    // SaveDirectory deliberately stays isolated until SoH restarts. Returning to
    // a solo Minecraft world must never write the co-op context to a solo file.
}
// Each co-op branch keeps its own copies of the save slots, so solo files are never written.
void UseCoopSaves(const std::string& key){
    SaveManager::Instance->ThreadPoolWait();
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
    bool changed;
    {std::lock_guard lock(savePathMutex);changed=coopSavePath!=folder;coopSavePath=folder;}
    // Existing files are loaded through the original save loader; new branches
    // start with the currently loaded local save, entirely inside CoopSaves.
    if(changed&&existing){SaveManager::Instance->LoadFile(slot);gSaveContext.fileNum=slot;
        if(gPlayState->sceneNum>=0&&gPlayState->sceneNum<124){auto& flags=gSaveContext.sceneFlags[gPlayState->sceneNum];
            gPlayState->actorCtx.flags.chest=flags.chest;gPlayState->actorCtx.flags.swch=flags.swch;
            gPlayState->actorCtx.flags.clear=flags.clear;gPlayState->actorCtx.flags.collect=flags.collect;}
        gPlayState->nextEntranceIndex=gSaveContext.entranceIndex;gPlayState->transitionTrigger=TRANS_TRIGGER_START;
        gPlayState->transitionType=TRANS_TYPE_INSTANT;}
    SaveCoop();
}
// The team save on the host's server is keyed by the admin nickname and this code (max 32 characters).
std::string StoryCode(const std::string& key){
    std::string code;for(char c:key)if(c!='-'&&code.size()<32)code+=c;
    return code;
}
void BeginSession(const proto::CoopControl& control,const std::string& key){
    StopSession();
    UseCoopSaves(key);
    if(!nickname.empty())CVarSetString("gZeldaOnline.Nickname",nickname.c_str());
    std::uint32_t port=control.port;
    if(control.role==proto::kCoopHost){hostServer.Start();port=hostServer.Port();}
    auto endpoint="127.0.0.1:"+std::to_string(port);
    _putenv_s("OOT_SERVER",endpoint.c_str());
    active={key,control.role,control.port,control.epoch,control.mode};
    invited.clear();lastPartyRequest=lastSettingsRequest=0;state=proto::kCoopConnecting;
    Online::C()->Connect();
    Notification::Emit({.message="Online co-op uses a separate save. Restart SoH to return to solo saves."});
}
void DriveParty(){
    if(!Online::Connected()){state=proto::kCoopConnecting;return;}
    auto now=GetTickCount64();bool story=active.mode==proto::kCoopStory;
    if(active.role==proto::kCoopHost){
        if(!Online::HasParty()){
            if(now-lastPartyRequest>=3000){
                Online::SendParty(story,StoryCode(active.key),true);lastPartyRequest=now;
                SPDLOG_INFO("SoHCraft: creating the online party (Story Co-op {})",story?"on":"off");
            }
            state=proto::kCoopConnecting;return;
        }
        if(Online::IsAdmin()){
            if(Online::StoryCoop()!=story&&now-lastSettingsRequest>=3000){
                Online::SendParty(story,StoryCode(active.key),false);lastSettingsRequest=now;
                SPDLOG_INFO("SoHCraft: switching the online party to {}",story?"Story Co-op":"MMO");
            }
            Online::Invite(invited,now);
        }
    }else if(!Online::HasParty()){
        if(now-lastPartyRequest>=1000&&Online::AcceptInvite())lastPartyRequest=now;
        state=proto::kCoopConnecting;return;
    }
    state=proto::kCoopInParty;
}
void ReadPlayers(Link& link){
    proto::CoopPlayers players{};if(!link.ReadCoopPlayers(players))return;
    auto text=[](const char* value){return std::string(value,strnlen(value,proto::kCoopNameBytes));};
    nickname=text(players.self);
    steveNames.clear();
    for(unsigned i=0;i<players.steveCount&&i<proto::kMaxCoopNames;++i)steveNames.push_back(text(players.steve[i]));
}
}

bool RemotePlayerIsSteve(std::string_view name){
    if(!active.role)return false;
    for(const auto& steve:steveNames)if(steve==name)return true;
    return false;
}

void TickCoopSession(Link& link){
    ReadPlayers(link);
    proto::CoopControl control{};
    if(!link.ReadCoopControl(control))return;
    if(!link.McAlive()||control.role==proto::kCoopNone){StopSession();link.WriteCoopStatus(control.epoch,proto::kCoopIdle,0);return;}
    std::string key(control.key,strnlen(control.key,sizeof(control.key)));
    bool valid=control.role<=proto::kCoopGuest&&ValidCoopKey(key)&&(control.mode==proto::kCoopStory||control.mode==proto::kCoopMmo)
        &&(control.role==proto::kCoopHost||(control.port>0&&control.port<65536));
    if(!valid||failedEpoch==control.epoch){link.WriteCoopStatus(control.epoch,proto::kCoopFailed,0);return;}
    try {
        bool changed=active.epoch!=control.epoch||active.key!=key||active.role!=control.role||active.port!=control.port;
        if(changed){
            if(!Loaded()){link.WriteCoopStatus(control.epoch,proto::kCoopWaitingForSave,0);return;}
            BeginSession(control,key);
        }
        active.mode=control.mode; // A host may switch between Story Co-op and MMO without restarting.
        if(active.role==proto::kCoopHost&&!hostServer.Running())throw std::runtime_error("OOTServer stopped; see Game/OOTServer/OOTServer.log");
        DriveParty();
        link.WriteCoopStatus(control.epoch,state,hostServer.Port());
    } catch(const std::exception& error) {
        SPDLOG_ERROR("SoHCraft: online co-op could not start: {}",error.what());
        failedEpoch=control.epoch;StopSession();
        Notification::Emit({.message=std::string("Online co-op could not start: ")+error.what()});
        link.WriteCoopStatus(control.epoch,proto::kCoopFailed,0);
    }
}
}
extern "C" int SoHCraft_HidesRemotePlayer(const char* nickname){
    return nickname&&sohcraft::RemotePlayerIsSteve(nickname);
}
#else
namespace sohcraft {
void TickCoopSession(Link&){}
bool RemotePlayerIsSteve(std::string_view){return false;}
}
extern "C" int SoHCraft_HidesRemotePlayer(const char*){return 0;}
#endif
