#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include "src/overlays/actors/ovl_En_Rd/z_en_rd.h"
#include "src/overlays/actors/ovl_En_Mb/z_en_mb.h"
#include "src/overlays/actors/ovl_En_Sw/z_en_sw.h"
#include "src/overlays/actors/ovl_En_Door/z_en_door.h"
#include "src/overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
#include "Protocol.h"
#include "Coordinates.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <thread>
#include <vector>
using namespace sohcraft;
using Clock=std::chrono::steady_clock;
int main(int argc,char** argv) {
    if(argc!=5) return 2;
    HANDLE mapping=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,proto::kMappingName);
    if(!mapping) return 3;
    auto* base=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,proto::kMappingBytes));
    if(!base) return 4;
    auto* header=reinterpret_cast<proto::Header*>(base);
    if(header->version!=proto::kVersion || (header->mcPid && GetTickCount64()-header->mcHeartbeatMs<3000)) return 5;
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,header->skyrimPid);
    wchar_t path[32768];DWORD size=32768;
    if(!process || !QueryFullProcessImageNameW(process,0,path,&size)
        || std::filesystem::path(path)!=std::filesystem::absolute(argv[3])) return 6;
    // Never write native process memory: all test control uses the mod's IPC.
    HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,header->skyrimPid);
    MODULEENTRY32W module{};module.dwSize=sizeof(module);if(!Module32FirstW(modules,&module)) return 7;
    auto address=[&](const char* symbol){return std::stoull(symbol,nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);};
    uintptr_t globalPlay=address(argv[1]),globalSave=address(argv[2]);
    auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<void*>(addr),data,bytes,&got)&&got==bytes;};
    static PlayState play{};static SaveContext save{};Player player{};uintptr_t ptr=0,playerPtr=0;
    auto snapshot=[&](){
        if(!read(globalPlay,&ptr,sizeof(ptr)) || !ptr || !read(ptr,&play,sizeof(play)) || !read(globalSave,&save,sizeof(save)))return false;
        playerPtr=reinterpret_cast<uintptr_t>(play.actorCtx.actorLists[ACTORCAT_PLAYER].head);
        return playerPtr && read(playerPtr,&player,sizeof(player));
    };
    proto::SkyState sky{};proto::McState mc{};bool followNative=false,tamperMotion=false;unsigned renderedEpoch=~0u;
    auto renderPacket=[&](unsigned type,const void* data,unsigned bytes) {
        auto* ring=base+proto::kOffRenderRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        unsigned total=(8+bytes+7)&~7;auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);
        if(h-t+total>proto::kRenRingDataBytes || h%proto::kRenRingDataBytes+total>proto::kRenRingDataBytes)return;
        unsigned hdr[]={type,bytes};auto* to=ring+proto::kRenRingDataOff+h%proto::kRenRingDataBytes;
        std::memcpy(to,hdr,8);std::memcpy(to+8,data,bytes);InterlockedExchange64(head,h+total);
    };
    auto skyRead=[&](){for(int attempt=0;attempt<20;++attempt) {
        auto seq=*reinterpret_cast<volatile LONG*>(base+proto::kOffSkyState);if(seq&1)continue;
        std::memcpy(&sky,base+proto::kOffSkyState,sizeof(sky));MemoryBarrier();
        if(seq==*reinterpret_cast<volatile LONG*>(base+proto::kOffSkyState))return true;
    }return false;};
    auto pump=[&](){
        if(!skyRead())return;
        if((mc.flags&proto::kMcInWorld) && renderedEpoch!=sky.collisionEpoch) {
            struct {proto::RenTexture header;unsigned color;} texture{{1,1,1,0},0xFFFFFFFF};
            struct {proto::RenAvatar header;proto::RenBatch batch;proto::RenVertex vertices[3];} avatar{{1,3},{1,0,3,0},
                {{-.3f,0,0,0,0,0xFFFFFFFF,0xF0F,0},{.3f,0,0,1,0,0xFFFFFFFF,0xF0F,0},{0,1.8f,0,0.5f,1,0xFFFFFFFF,0xF0F,0}}};
            renderPacket(proto::kRenTexture,&texture,sizeof(texture));renderPacket(proto::kRenAvatar,&avatar,sizeof(avatar));
            renderedEpoch=sky.collisionEpoch;
        }
        if(!tamperMotion && (followNative || (sky.flags&proto::kSkyNativePlayer))) {mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;}
        mc.teleportAck=sky.teleportSeq;mc.healthSession=sky.healthSession;mc.healthRevision=sky.healthRevision;
        mc.health=sky.health;mc.maxHealth=sky.maxHealth;mc.eyeHeight=1.62;mc.fovDeg=70;mc.cameraMode=1;
        auto* seq=reinterpret_cast<LONG*>(base+proto::kOffMcState);
        LONG before=InterlockedCompareExchange(seq,0,0);mc.seq=before+1;InterlockedExchange(seq,before+1);
        std::memcpy(base+proto::kOffMcState+4,reinterpret_cast<char*>(&mc)+4,sizeof(mc)-4);MemoryBarrier();InterlockedExchange(seq,before+2);
        header->mcPid=GetCurrentProcessId();InterlockedExchange64(reinterpret_cast<LONG64*>(&header->mcHeartbeatMs),GetTickCount64());
    };
    auto wait=[&](auto predicate,int ms){auto until=Clock::now()+std::chrono::milliseconds(ms);
        while(Clock::now()<until) {pump();if(snapshot() && predicate())return true;std::this_thread::sleep_for(std::chrono::milliseconds(16));}return false;};
    auto interact=[&](){
        auto* ring=base+proto::kOffEventRing;auto* head=reinterpret_cast<LONG64*>(ring);auto* tail=reinterpret_cast<LONG64*>(ring+0x40);
        auto h=InterlockedCompareExchange64(head,0,0),t=InterlockedCompareExchange64(tail,0,0);if(h-t>=proto::kEventRingEntries)return;
        proto::McEvent event{};event.type=proto::kEvNativeInteract;
        std::memcpy(ring+proto::kEventRingDataOff+(h%proto::kEventRingEntries)*sizeof(event),&event,sizeof(event));
        InterlockedExchange64(head,h+1);
    };
    if(!wait([&]{return (sky.flags&proto::kSkyInGame);},15000))return 8;

    auto actors=[&](auto callback) {
        for(auto& list:play.actorCtx.actorLists) {
            auto at=reinterpret_cast<uintptr_t>(list.head);
            for(int i=0;i<512&&at;++i) {
                Actor a{};if(!read(at,&a,sizeof(a)))break;callback(at,a);at=reinterpret_cast<uintptr_t>(a.next);
            }
        }
    };
    mc.flags=proto::kMcInWorld|proto::kMcOnGround;mc.x=sky.posX;mc.y=sky.posY;mc.z=sky.posZ;
    wait([]{return false;},2500);
    std::string mode=argv[4];
    if(mode=="inspect") {
        DWORD foregroundPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
        std::cout<<"Sky flags="<<sky.flags<<" foreground="<<foregroundPid<<" host="<<header->skyrimPid<<" state flags="<<player.stateFlags1<<","<<player.stateFlags2<<" freeze="<<player.actor.freezeTimer<<" health="<<save.health<<std::endl;
        actors([&](uintptr_t,Actor a){std::cout<<"Actor "<<std::hex<<a.id<<std::dec<<" category="<<int(a.category)<<" pos="<<a.world.pos.x<<","<<a.world.pos.y<<","<<a.world.pos.z<<" yaw="<<a.shape.rot.y<<" rot="<<a.shape.rot.x<<","<<a.shape.rot.z<<" params="<<a.params<<std::endl;});
        std::cout<<"Scene="<<play.sceneNum<<" room="<<int(play.roomCtx.curRoom.num)<<" age="<<save.linkAge<<" feet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<std::endl;
    } else if(mode=="platform") {

        uintptr_t targetPtr=0;Actor target{};
        actors([&](uintptr_t addr,Actor a){if(a.id==ACTOR_BG_YDAN_HASI && a.params==0){targetPtr=addr;target=a;}});
        if(!targetPtr){std::cerr<<"FAIL no Deku Tree water platform\n";return 1;}
        BgActor bg{};int bgId=-1;
        for(int i=0;i<BG_ACTOR_MAX;i++)if(reinterpret_cast<uintptr_t>(play.colCtx.dyna.bgActors[i].actor)==targetPtr){bg=play.colCtx.dyna.bgActors[i];bgId=i;}
        if(bgId<0){std::cerr<<"FAIL no registered native platform\n";return 1;}
        static proto::Platforms table{};
        auto platformsRead=[&](){for(int attempt=0;attempt<20;attempt++) {
            auto seq=*reinterpret_cast<volatile LONG*>(base+proto::kOffPlatforms);if(seq&1 || !seq)continue;
            std::memcpy(&table,base+proto::kOffPlatforms,sizeof(table));MemoryBarrier();
            if(seq==*reinterpret_cast<volatile LONG*>(base+proto::kOffPlatforms))return table.worldId==sky.worldId && table.epoch==sky.collisionEpoch;
        }return false;};
        proto::PlatformRecord record{};unsigned stableId=0;
        auto findRecord=[&](){if(!platformsRead())return false;
            auto p=ToMinecraft({bg.curTransform.pos.x,bg.curTransform.pos.y,bg.curTransform.pos.z},sky.worldId);
            for(unsigned j=0;j<table.count;j++) {
                auto r=table.records[j];if((stableId && r.id==stableId) || (!stableId && std::hypot(r.x-p.x,r.z-p.z)<0.1)) {record=r;stableId=r.id;return true;}
            }return false;};
        if(!wait(findRecord,5000)){std::cerr<<"FAIL missing platform stream\n";return 1;}
        CollisionHeader initialCol{};read(reinterpret_cast<uintptr_t>(bg.colHeader),&initialCol,sizeof(initialCol));
        std::vector<CollisionPoly> nativePolys(initialCol.numPolygons);read(reinterpret_cast<uintptr_t>(play.colCtx.dyna.polyList)+bg.dynaLookup.polyStartIndex*sizeof(CollisionPoly),nativePolys.data(),nativePolys.size()*sizeof(CollisionPoly));
        std::cout<<"Platform id="<<record.id<<" polyCount="<<record.count<<" bg="<<bgId<<" cur="<<bg.curTransform.pos.y<<std::endl;
        for(auto poly:nativePolys)std::cout<<"nativepoly y="<<poly.normal.y<<" flags="<<poly.flags_vIA<<" dist="<<poly.dist<<std::endl;
        double localHeight=-1e9;
        for(unsigned j=record.first;j<record.first+record.count;j++)for(int v=0;v<3;v++)localHeight=std::max(localHeight,double(table.triangles[j].v[v*3+1]));
        double height=record.matrix[4]*localHeight;
        mc.x=record.x;mc.y=record.y+height;mc.z=record.z;followNative=false;tamperMotion=true;
        wait([]{return false;},500);
        unsigned firstSeq=table.seq,changes=0,lastSeq=table.seq;double minX=record.x,maxX=record.x;bool ground=false;double maxError=0;unsigned alignedSamples=0;
        auto until=Clock::now()+std::chrono::seconds(9);
        while(Clock::now()<until) {
            snapshot();bg=play.colCtx.dyna.bgActors[bgId];
            if(!findRecord()){std::cerr<<"FAIL platform identity or scene changed\n";return 1;}
            if(record.id!=stableId || !record.count || !(record.flags&1)){std::cerr<<"FAIL platform transport flags\n";return 1;}
            if(table.seq!=lastSeq){changes++;lastSeq=table.seq;}
            minX=std::min(minX,record.x);maxX=std::max(maxX,record.x);
            // Compare the local matrix export with the real engine's rounded dynamic vertices.
            CollisionHeader collision{};if(!read(reinterpret_cast<uintptr_t>(bg.colHeader),&collision,sizeof(collision)))return 1;
            std::vector<Vec3s> local(collision.numVertices),worldVertices(collision.numVertices);
            if(!read(reinterpret_cast<uintptr_t>(collision.vtxList),local.data(),local.size()*sizeof(Vec3s))
                || !read(reinterpret_cast<uintptr_t>(play.colCtx.dyna.vtxList)+bg.vtxStartIndex*sizeof(Vec3s),worldVertices.data(),worldVertices.size()*sizeof(Vec3s)))return 1;
            auto nativePose=ToMinecraft({bg.curTransform.pos.x,bg.curTransform.pos.y,bg.curTransform.pos.z},sky.worldId);
            bool aligned=std::sqrt(std::pow(record.x-nativePose.x,2)+std::pow(record.y-nativePose.y,2)+std::pow(record.z-nativePose.z,2))<0.005;
            double sampleError=0;
            for(unsigned v=0;aligned && v<local.size();v++) {
                double localv[]={local[v].x/40.0,local[v].y/40.0,local[v].z/40.0};auto worldp=ToMinecraft({double(worldVertices[v].x),double(worldVertices[v].y),double(worldVertices[v].z)},sky.worldId);
                double exportv[]={record.x,record.y,record.z};
                for(int row=0;row<3;row++)for(int c=0;c<3;c++)exportv[row]+=record.matrix[row*3+c]*localv[c];
                sampleError=std::max(sampleError,std::sqrt(std::pow(exportv[0]-worldp.x,2)+std::pow(exportv[1]-worldp.y,2)+std::pow(exportv[2]-worldp.z,2)));
            }
            BgActor after{};
            uintptr_t bgAddress=ptr+offsetof(PlayState,colCtx)+offsetof(CollisionContext,dyna)+offsetof(DynaCollisionContext,bgActors)+bgId*sizeof(BgActor);
            if(aligned && read(bgAddress,&after,sizeof(after)) && std::memcmp(&after.curTransform,&bg.curTransform,sizeof(bg.curTransform))==0) {
                ++alignedSamples;maxError=std::max(maxError,sampleError);
            }
            mc.x=record.x;mc.y=record.y+height;mc.z=record.z;mc.platformId=record.id;pump();
            ground|=(player.actor.bgCheckFlags&1) && player.actor.floorBgId==bgId;
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
        if(changes<80 || maxX-minX<1 || maxError>0.06 || alignedSamples<20 || !ground) {
            DWORD foregroundPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
            std::cerr<<"State sky="<<sky.flags<<" native="<<header->skyrimPid<<" foreground="<<foregroundPid<<" floor="<<player.actor.floorHeight<<" bg="<<player.actor.floorBgId<<" targetBg="<<bgId<<" nativefeet="<<player.actor.world.pos.x<<","<<player.actor.world.pos.y<<","<<player.actor.world.pos.z<<" MC="<<mc.x<<","<<mc.y<<","<<mc.z<<" height="<<height<<" stateFlags="<<player.stateFlags1<<"\n";
            std::cerr<<"FAIL native moving platform changes="<<changes<<" travel="<<maxX-minX<<" maxError="<<maxError<<" aligned="<<alignedSamples<<" ground="<<ground<<std::endl;return 1;
        }
        std::cout<<"PASS actual Deku Tree floating platform exports stable affine mesh at 20Hz: updates="<<changes<<" travel="<<maxX-minX<<" maxError="<<maxError<<" aligned="<<alignedSamples<<std::endl;
        std::cout<<"PASS native Link floor contact follows Steve on dynamic platform\n";
    } else return 9;
    return 0;
}
