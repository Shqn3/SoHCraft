#pragma once
#include "Coordinates.h"
#include "Protocol.h"
#include "TerrainClip.h"
#include <cstring>
#include <map>
#include <bit>

namespace sohcraft {
// Native assets remain immutable. Only this scene's Minecraft-owned masks are cut.
class TerrainDamage {
    using Key = std::tuple<int,int,int>;
    std::map<Key,std::array<std::uint64_t,64>> sections;
    std::vector<Clip::Box> boxes;
    std::uint32_t world = ~0u, generation = ~0u;
    std::uint64_t serial = 0;
    void Rebuild() {
        std::vector<Clip::Cube> cubes;
        const int ox=int(world%64)*int(SceneStride), oz=int(world/64)*int(SceneStride);
        for (const auto& [key,bits]:sections) {
            auto [sx,sy,sz]=key;
            for(int w=0;w<64;++w)for(auto b=bits[w];b;b&=b-1) {
                int bit=w*64+std::countr_zero(b);
                cubes.push_back({sx*16+(bit&15)-ox,sy*16+(bit>>8),sz*16+((bit>>4)&15)-oz});
            }
        }
        boxes=Clip::Merge(cubes); ++serial;
    }
public:
    void SetWorld(std::uint32_t value) {
        if(world==value)return;
        world=value;generation=~0u;sections.clear();boxes.clear();++serial;
    }
    void Clear() { world=~0u;generation=~0u;sections.clear();boxes.clear();++serial; }
    std::uint64_t Revision() const { return serial; }
    std::size_t SectionCount() const { return sections.size(); }
    bool Empty() const { return sections.empty(); }
    bool Message(unsigned type,const std::uint8_t* data,unsigned bytes) {
        if(type==proto::kRenTerrainReset) {
            if(bytes!=8)return false;
            std::uint32_t h[2];std::memcpy(h,data,8);
            if(h[0]!=world)return false;
            if(generation==h[1])return false;
            generation=h[1];sections.clear();boxes.clear();++serial;return true;
        }
        if(type!=proto::kRenDug || bytes<sizeof(proto::RenDug))return false;
        proto::RenDug h;std::memcpy(&h,data,sizeof(h));
        if(h.worldId!=world || h.pad!=generation || h.count>4096 ||
           bytes!=sizeof(h)+(h.count?512:0) || std::abs(double(h.sx))>10000 ||
           std::abs(double(h.sy))>128 || std::abs(double(h.sz))>10000)return false;
        Key key{h.sx,h.sy,h.sz};
        if(!h.count) { if(!sections.erase(key))return false;Rebuild();return true; }
        std::array<std::uint64_t,64> bits;std::memcpy(bits.data(),data+sizeof(h),512);
        unsigned count=0;for(auto b:bits)count+=std::popcount(b);
        if(count!=h.count || (!sections.contains(key)&&sections.size()>=512))return false;
        if(auto it=sections.find(key);it!=sections.end()&&it->second==bits)return false;
        sections[key]=bits;Rebuild();return true;
    }
    bool IsDug(Point native) const {
        if(sections.empty() || !ValidZeldaPosition(native))return false;
        auto p=ToMinecraft(native,world);
        int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z));
        auto it=sections.find({int(std::floor(x/16.0)),int(std::floor(y/16.0)),int(std::floor(z/16.0))});
        int bit=(x&15)+16*(z&15)+256*(y&15);
        return it!=sections.end() && (it->second[bit/64]&(1ull<<(bit%64)));
    }
    bool IntersectsBody(Point feet,double height,double radius) const {
        if(boxes.empty() || !ValidZeldaPosition(feet) || !std::isfinite(height) || !std::isfinite(radius) || height<=0 || radius<0)return false;
        const double lo[]={ (feet.x-radius)/UnitsPerBlock,feet.y/UnitsPerBlock,(feet.z-radius)/UnitsPerBlock };
        const double hi[]={ (feet.x+radius)/UnitsPerBlock,(feet.y+height)/UnitsPerBlock,(feet.z+radius)/UnitsPerBlock };
        for(const auto& box:boxes) {
            bool overlap=true;
            for(int a=0;a<3;++a)if(hi[a]<=box.lo[a] || lo[a]>=box.hi[a])overlap=false;
            if(overlap)return true;
        }
        return false;
    }
    bool Cut(const Clip::Poly& poly,std::vector<Clip::Poly>& out) const {
        std::vector<Clip::Box> candidates;
        for(const auto& box:boxes)if(Clip::Touches(poly,box))candidates.push_back(box);
        if(candidates.empty())return false;
        return Clip::Subtract(poly,candidates,out);
    }
    void Collision(const proto::ColTri& source,std::vector<proto::ColTri>& out) const {
        if(!(source.flags&proto::kTriDiggable)||boxes.empty()) {out.push_back(source);return;}
        float vertices[9];
        for(int i=0;i<3;++i) {
            auto p=ToZelda({source.v[3*i],source.v[3*i+1],source.v[3*i+2]},world);
            vertices[3*i]=float(p.x/UnitsPerBlock);vertices[3*i+1]=float(p.y/UnitsPerBlock);vertices[3*i+2]=float(p.z/UnitsPerBlock);
        }
        auto poly=Clip::FromTriangle(vertices,vertices+3,vertices+6);
        std::vector<Clip::Poly> pieces;
        if(!Cut(poly,pieces)){out.push_back(source);return;}
        auto ghost=source;ghost.flags|=proto::kTriGhost;out.push_back(ghost);
        for(const auto& piece:pieces)for(size_t j=1;j+1<piece.size();++j) {
            auto tri=source;const size_t ids[]={0,j,j+1};
            for(int k=0;k<3;++k) {
                auto& v=piece[ids[k]];
                auto p=ToMinecraft({v.p[0]*UnitsPerBlock,v.p[1]*UnitsPerBlock,v.p[2]*UnitsPerBlock},world);
                tri.v[3*k]=float(p.x);tri.v[3*k+1]=float(p.y);tri.v[3*k+2]=float(p.z);
            }
            out.push_back(tri);
        }
    }
};
}
