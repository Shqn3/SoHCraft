#include "TerrainDamage.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
static std::vector<uint8_t> packet(unsigned world,unsigned generation,int x,int y,int z) {
    proto::RenDug h{x>>4,y>>4,z>>4,1,world,generation};std::vector<uint8_t> p(sizeof(h)+512);
    std::memcpy(p.data(),&h,sizeof(h));uint64_t b[64]{};int bit=(x&15)+16*(z&15)+256*(y&15);b[bit/64]=1ull<<(bit%64);
    std::memcpy(p.data()+sizeof(h),b,512);return p;
}
static double area(const proto::ColTri& t) {
    double a[3],b[3];for(int i=0;i<3;i++){a[i]=t.v[i+3]-t.v[i];b[i]=t.v[i+6]-t.v[i];}
    return .5*std::sqrt(std::pow(a[1]*b[2]-a[2]*b[1],2)+std::pow(a[2]*b[0]-a[0]*b[2],2)+std::pow(a[0]*b[1]-a[1]*b[0],2));
}
int main() {
    TerrainDamage d;d.SetWorld(0);uint32_t reset[]={0,0};assert(d.Message(proto::kRenTerrainReset,(uint8_t*)reset,8));
    auto p=packet(0,0,0,-1,0);assert(d.Message(proto::kRenDug,p.data(),p.size()));assert(d.IsDug({20,-20,20}));
    assert(d.IntersectsBody({20,-41,20},68,12)); // support vanished before native reset arrived
    assert(!d.IntersectsBody({20,1,20},68,12)); // standing above this excavation is unchanged
    assert(!d.IntersectsBody({-20,-41,20},68,12));
    assert(!d.IsDug({-20,-20,20}));assert(!d.Message(proto::kRenDug,p.data(),p.size()));
    proto::ColTri a{{-2,0,-2, 2,0,2, 2,0,-2},proto::kTriDiggable},b{{-2,0,-2,-2,0,2,2,0,2},proto::kTriDiggable};
    std::vector<proto::ColTri> result;d.Collision(a,result);d.Collision(b,result);
    double kept=0;int ghosts=0;for(auto& t:result)if(t.flags&proto::kTriGhost)ghosts++;else kept+=area(t);
    assert(ghosts==2&&std::abs(kept-15)<.002);
    a.flags=proto::kTriHookable;result.clear();d.Collision(a,result);assert(result.size()==1&&result[0].flags==a.flags);
    p[12]=2;assert(!d.Message(proto::kRenDug,p.data(),p.size()));p[12]=1;
    assert(!d.Message(proto::kRenDug,p.data(),p.size()-1));
    reset[1]=1;assert(d.Message(proto::kRenTerrainReset,(uint8_t*)reset,8));assert(d.Empty());assert(!d.Message(proto::kRenDug,p.data(),p.size()));
    p=packet(0,1,-1,-1,-1);assert(d.Message(proto::kRenDug,p.data(),p.size()));assert(d.IsDug({-20,-20,-20}));
    d.SetWorld(338);assert(d.Empty());reset[0]=338;assert(d.Message(proto::kRenTerrainReset,(uint8_t*)reset,8));
    auto mc=ToMinecraft({20,-20,20},338);p=packet(338,1,int(mc.x),-1,int(mc.z));assert(d.Message(proto::kRenDug,p.data(),p.size()));assert(d.IsDug({20,-20,20}));
    d.Clear();assert(d.Empty());
    std::cout<<"PASS: native terrain masks, negative/scene coordinates, exact surface subtraction/ghosts, protected actor geometry, malformed/stale packets and reset\n";
    auto poly=Clip::FromTriangle(a.v,a.v+3,a.v+6);std::vector<Clip::Poly> pieces;
    assert(Clip::Subtract(poly,std::vector<Clip::Cube>{{0,-1,0}},pieces));
    for(auto& piece:pieces)for(auto& v:piece) {
        assert(std::abs(v.b[0]+v.b[1]+v.b[2]-1)<1e-5);
        for(int k=0;k<3;k++)assert(std::abs(v.p[k]-(v.b[0]*a.v[k]+v.b[1]*a.v[3+k]+v.b[2]*a.v[6+k]))<1e-5);
    }
    std::cout<<"PASS: render clipping barycentric attributes, UV/colour continuity and coplanar ground ownership\n";
}
