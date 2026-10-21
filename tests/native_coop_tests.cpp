#include "AnchorRing.h"
#include "CoopPolicy.h"
#include "Protocol.h"
#include <array>
#include <cassert>
#include <iostream>
int main(){
    static_assert(sohcraft::proto::kVersion==37);
    static_assert(sohcraft::proto::kMcInWater==(1u<<20));
    static_assert(sohcraft::proto::kEvSpinCharge==13);
    static_assert(sohcraft::proto::kSkyCucco==(1<<11));
    static_assert(sohcraft::proto::kSkyRiding==(1<<9));
    static_assert(offsetof(sohcraft::proto::SkyState,riderYaw)==0x58);
    static_assert(sizeof(sohcraft::proto::SkyState)==0x60);
    static_assert(sohcraft::proto::kSkyLinkControl==(1<<8));
    assert(sohcraft::AnchorSharedType("PLAYER_UPDATE"));
    for(auto type:{"UPDATE_TEAM_STATE","SET_FLAG","UNSET_FLAG","GIVE_ITEM","UPDATE_DUNGEON_ITEMS","UPDATE_BEANS_COUNT","SET_CHECK_STATUS","ENTRANCE_DISCOVERED"})assert(sohcraft::CoopProgressPacket(type));
    for(auto type:{"PLAYER_UPDATE","ALL_CLIENT_STATE","UPDATE_CLIENT_STATE","REQUEST_TEAM_STATE"})assert(!sohcraft::CoopProgressPacket(type));
    assert(sohcraft::CoopLinkVisible(false,42,42,100,101));
    assert(!sohcraft::CoopLinkVisible(true,42,42,100,101));
    assert(!sohcraft::CoopLinkVisible(false,42,43,100,101));
    assert(!sohcraft::CoopLinkVisible(false,42,42,100,3101));
    assert(sohcraft::ValidCoopKey("01234567-89ab-cdef-0123-456789abcdef"));
    for(auto key:{"../Save","C:/Save","","01234567-89AB-cdef-0123-456789abcdef"})assert(!sohcraft::ValidCoopKey(key));
    assert(sohcraft::AnchorSharedType("GIVE_ITEM")&&!sohcraft::AnchorSharedType("DAMAGE_PLAYER"));
    alignas(64) std::array<std::uint8_t,1024> ring{};std::string packet;
    assert(sohcraft::WriteAnchorRing(ring.data(),ring.size(),"first"));assert(sohcraft::WriteAnchorRing(ring.data(),ring.size(),"second"));
    assert(sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet)&&packet=="first");
    assert(sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet)&&packet=="second");
    assert(!sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet));
    for(int i=0;i<1000;++i){auto value=std::to_string(i)+std::string(i%89,'x');
        assert(sohcraft::WriteAnchorRing(ring.data(),ring.size(),value));
        assert(sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet)&&packet==value);}
    ring.fill(0);
    assert(sohcraft::WriteAnchorRing(ring.data(),ring.size(),std::string(512,'x')));
    assert(sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet));
    assert(!sohcraft::WriteAnchorRing(ring.data(),ring.size(),std::string(800,'x')));
    assert(!sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet));
    assert(sohcraft::WriteAnchorRing(ring.data(),ring.size(),std::string(800,'x')));
    assert(!sohcraft::WriteAnchorRing(ring.data(),ring.size(),std::string(200,'x')));
    assert(sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet)&&packet.size()==800);
    ring.fill(0);*reinterpret_cast<std::uint64_t*>(ring.data())=16;*reinterpret_cast<std::uint32_t*>(ring.data()+128)=0xffffffff;
    assert(!sohcraft::ReadAnchorRing(ring.data(),ring.size(),packet));
    assert(*reinterpret_cast<std::uint64_t*>(ring.data()+64)==16);
    std::cout<<"PASS: Anchor namespace, progress allowlist, bounded ring ordering/wrap/full/corruption\n";
}
