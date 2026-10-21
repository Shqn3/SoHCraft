#include "Link.h"
#include "Coordinates.h"
#include "Collision.h"
#include <atomic>
#include <cassert>
#include <cstring>
#include <iostream>
#include <memory>
#include <limits>

using namespace sohcraft;
int main() {
    for(unsigned file=0;file<3;++file) for(unsigned scene=0;scene<110;++scene) for(bool adult:{false,true}) for(bool mq:{false,true}) {
        unsigned world=WorldId(file,scene,adult,mq);
        Point p{-1234.5,50.25,-809.125};
        Point restored=ToZelda(ToMinecraft(p,world),world);
        assert(std::abs(restored.x-p.x)<1e-6 && std::abs(restored.y-p.y)<1e-6 && std::abs(restored.z-p.z)<1e-6);
        assert(ValidZeldaPosition(restored));
    }
    assert(!ValidZeldaPosition({std::numeric_limits<double>::quiet_NaN(),0,0}));
    assert(!ValidZeldaPosition({33000,0,0}));
    assert(Region(-0.1)==-1 && Region(-8)==-1 && Region(-8.1)==-2);
    assert(MinecraftYawToZelda(ZeldaYawToMinecraft(16384))==16384);
    // OoT entity queries exclude bit 1. Camera/projectile exclusions still
    // collide with players; the packed vertex index must never affect this.
    for (unsigned flags=0;flags<8;++flags) for (unsigned vertex : {0u,1u,4095u,8191u}) {
        assert(PlayerCollisionPolygon(static_cast<std::uint16_t>((flags<<13)|vertex)) == ((flags&2)==0));
    }
    proto::ColTri triangle{{-1,0,-1, 1,0,-1, 0,0,1},0};
    assert(Overlaps(triangle,{0,0,0}) && Overlaps(triangle,{-1,-1,-1}));
    auto packet=TrianglePacket({triangle},{0,0,0},42);
    proto::ColRegion hdr{};std::memcpy(&hdr,packet.data(),sizeof(hdr));
    assert(hdr.count==1 && hdr.epoch==42 && packet.size()==sizeof(hdr)+sizeof(triangle));
    // An old client can retain protocol 20's shorter mapping. Fail cleanly instead of
    // writing the new body table outside that view, and allow a retry after it closes.
    HANDLE oldMapping=::CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,
        DWORD(proto::kOffActorBodies>>32),DWORD(proto::kOffActorBodies),proto::kMappingName);assert(oldMapping);
    auto& link=Link::Get();assert(!link.Create());::CloseHandle(oldMapping);assert(link.Create());
    HANDLE mapping=::OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,proto::kMappingName);assert(mapping);
    auto* base=static_cast<std::uint8_t*>(::MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,0));assert(base);
    auto at=[&](size_t off){return base+off;};
    auto* header=reinterpret_cast<proto::Header*>(base);
    assert(header->magic==proto::kMagic && header->version==proto::kVersion);
    assert(header->skyrimPid==::GetCurrentProcessId());
    header->mcHeartbeatMs=::GetTickCount64();assert(link.McAlive());
    header->mcHeartbeatMs=1;assert(!link.McAlive());
    proto::SkyState sky{};sky.worldId=42;sky.teleportSeq=789;sky.posX=-8.25;
    sky.flags=proto::kSkyInGame|proto::kSkyRiding;sky.riderYaw=-123.5f;
    link.WriteSkyState(sky);
    auto* snapshot=reinterpret_cast<proto::SkyState*>(at(proto::kOffSkyState));
    assert(snapshot->riderYaw==-123.5f && (snapshot->flags&proto::kSkyRiding));
    assert(snapshot->seq==2 && snapshot->worldId==42 && snapshot->posX==-8.25);
    auto* inventory=reinterpret_cast<proto::InventoryState*>(at(proto::kOffInventory));
    auto* actors=reinterpret_cast<proto::ActorTable*>(at(proto::kOffActorTable));actors->count=123;
    proto::InventoryState items{};items.flags=1;items.session=112;items.revision=3;items.counts[10]=1;items.counts[113]=500;
    std::strcpy(items.profileKey,"0123456789abcdef0123456789abcdef");items.slots[9]=10;std::strcpy(items.assetDirectory,"F:/soh 9.2.3");link.WriteInventory(items);
    assert(std::strcmp(inventory->profileKey,items.profileKey)==0);
    assert(inventory->seq==2 && inventory->session==112 && inventory->counts[113]==500 && inventory->slots[9]==10);
    assert(std::strcmp(inventory->assetDirectory,"F:/soh 9.2.3")==0 && actors->count==123);
    items.session=113;items.counts[10]=0;link.WriteInventory(items);assert(inventory->seq==4 && inventory->session==113 && inventory->counts[10]==0);
    auto* bodies=reinterpret_cast<proto::ActorBodies*>(at(proto::kOffActorBodies));
    proto::ActorBody body{77,0,100,2,200,1.125f,4.25f,0};
    link.WriteActorBodies(&body,1);
    assert(bodies->seq==2 && bodies->count==1 && bodies->bodies[0].radius==1.125f && bodies->bodies[0].formId==77);
    assert(actors->count==123 && inventory->session==113);
    link.WriteActorBodies(nullptr,0);assert(bodies->seq==4 && bodies->count==0);
    std::cout<<"PASS: native movement body publication/removal, protocol layout and combat/inventory isolation\n";
    auto* platformTable=reinterpret_cast<proto::Platforms*>(at(proto::kOffPlatforms));
    auto platforms=std::make_unique<proto::Platforms>();platforms->worldId=42;platforms->epoch=91;platforms->count=1;platforms->triCount=1;
    platforms->records[0]={77,1,0,1,120000.25,20,90000.75,{1,0,0,0,1,0,0,0,1},0};platforms->triangles[0]=triangle;
    link.WritePlatforms(*platforms);
    assert(platformTable->seq==2 && platformTable->count==1 && platformTable->worldId==42 && platformTable->epoch==91);
    assert(platformTable->records[0].id==77 && platformTable->records[0].x==120000.25 && platformTable->triangles[0].v[0]==-1);
    assert(bodies->seq==4 && actors->count==123 && inventory->session==113);
    platforms->count=proto::kMaxPlatforms+1;link.WritePlatforms(*platforms);assert(platformTable->seq==2);
    platforms->count=platforms->triCount=0;platforms->epoch=92;link.WritePlatforms(*platforms);
    assert(platformTable->seq==4 && platformTable->count==0 && platformTable->triCount==0 && platformTable->epoch==92);
    std::cout<<"PASS: platform affine collision publication, removal, bounds and adjacent-table isolation\n";
    auto* state=reinterpret_cast<proto::McState*>(at(proto::kOffMcState));
    state->seq=2;state->x=-7.5;state->teleportAck=789;state->platformId=77;
    state->flags=proto::kMcInWorld|proto::kMcMarketReDeadFreeze;
    proto::McState output{};assert(link.ReadMcState(output));assert(output.x==-7.5 && output.teleportAck==789 && output.platformId==77);
    assert(output.flags==(proto::kMcInWorld|proto::kMcMarketReDeadFreeze));
    state->seq=4;state->flags=proto::kMcInWorld;
    assert(link.ReadMcState(output) && !(output.flags&proto::kMcMarketReDeadFreeze));
    state->seq=3;state->x=999;assert(!link.ReadMcState(output));assert(output.x==-7.5);state->seq=4;
    link.PushInput(proto::kInKey,26,1);
    auto* input=reinterpret_cast<proto::InputEvent*>(at(proto::kOffInputRing+proto::kInputRingDataOff));
    assert(input->type==proto::kInKey && input->code==26 && input->a==1);
    for(unsigned i=0;i<proto::kInputRingEntries+10;++i) link.PushInput(proto::kInKey,4,1);
    auto* inputHead=reinterpret_cast<std::uint64_t*>(at(proto::kOffInputRing));
    assert(*inputHead==proto::kInputRingEntries);
    assert(link.WriteCollision(proto::kColTris,packet.data(),unsigned(packet.size())));
    auto* collision=reinterpret_cast<proto::ColMsgHeader*>(at(proto::kOffCollisionRing+proto::kColRingDataOff));
    assert(collision->type==proto::kColTris && collision->payloadBytes==packet.size());
    // Force the producer to wrap, leaving a padding record at the end.
    auto* colHead=reinterpret_cast<std::uint64_t*>(at(proto::kOffCollisionRing));
    auto* colTail=reinterpret_cast<std::uint64_t*>(at(proto::kOffCollisionRing+proto::kColRingTailOff));
    *colHead=*colTail=proto::kColRingDataBytes-16;
    assert(link.WriteCollision(proto::kColTris,packet.data(),unsigned(packet.size())));
    auto* padding=reinterpret_cast<proto::ColMsgHeader*>(at(proto::kOffCollisionRing+proto::kColRingDataOff+proto::kColRingDataBytes-16));
    assert(padding->type==proto::kColPad);
    *colTail=0;*colHead=proto::kColRingDataBytes;
    assert(!link.WriteCollision(proto::kColTris,packet.data(),unsigned(packet.size())));
    auto* evHead=reinterpret_cast<std::uint64_t*>(at(proto::kOffEventRing));
    auto* ev=reinterpret_cast<proto::McEvent*>(at(proto::kOffEventRing+proto::kEventRingDataOff));
    ev->type=proto::kEvPlayerDied;*evHead=1;
    proto::McEvent got{};assert(link.PopEvent(got) && got.type==proto::kEvPlayerDied);assert(!link.PopEvent(got));
    auto* control=reinterpret_cast<proto::OverlayCtl*>(at(proto::kOffOverlayCtl));
    auto* imageHeader=reinterpret_cast<proto::OverlaySlotHdr*>(at(proto::kOffOverlaySlotHdr+sizeof(proto::OverlaySlotHdr)));
    imageHeader->width=128;imageHeader->height=72;imageHeader->frameId=12;
    control->state=1|proto::kOverlayDirty;
    assert(link.AcquireOverlayFrame());assert(link.FrontHeader()->frameId==12);assert(control->state==2);assert(!link.AcquireOverlayFrame());
    control->state=3|proto::kOverlayDirty;assert(!link.AcquireOverlayFrame());
    auto* renHead=reinterpret_cast<std::uint64_t*>(at(proto::kOffRenderRing));
    auto* renTail=reinterpret_cast<std::uint64_t*>(at(proto::kOffRenderRing+proto::kRenRingTailOff));
    auto* ren=reinterpret_cast<proto::ColMsgHeader*>(at(proto::kOffRenderRing+proto::kRenRingDataOff));
    *ren={proto::kRenClearAll,0};*renHead=8;int messages=0;
    link.DrainRender([&](auto type,auto,auto bytes){assert(type==proto::kRenClearAll && bytes==0);++messages;});
    assert(messages==1 && *renTail==8);
    *renTail=0;*renHead=8;ren->payloadBytes=0xffffffff;
    link.DrainRender([&](auto,auto,auto){assert(false);});assert(*renTail==8);
    *renTail=0;*renHead=proto::kRenRingDataBytes+8;
    link.DrainRender([&](auto,auto,auto){assert(false);});assert(*renTail==*renHead);
    ::UnmapViewOfFile(base);::CloseHandle(mapping);
    std::cout << "PASS: coordinates, scene/save separation, negative region boundaries, collision packets, IPC handshake, inventory publication/adjacent-table isolation, seqlocks, stale heartbeat, input overflow, collision wrap/backpressure, death event, overlay triple buffer\n";
}
