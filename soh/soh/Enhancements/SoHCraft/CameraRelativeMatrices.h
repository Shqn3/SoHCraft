#pragma once
#include <z64.h>
#include <cmath>
#include <unordered_map>

namespace sohcraft {
// Camera-centered sky models must follow the same eye as the view matrix on
// every present, even between Zelda draws. Keep their own rotation and scale.
class CameraRelativeMatrices {
    struct Entry { MtxF source;Vec3f offset; };
    std::unordered_map<Mtx*,Entry> entries;
    static bool Finite(Vec3f p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
public:
    void Clear() { entries.clear(); }
    void Record(Mtx* address,const MtxF& source,Vec3f eye) {
        Vec3f offset{source.xw-eye.x,source.yw-eye.y,source.zw-eye.z};
        if(address && Finite(eye) && Finite(offset)) entries[address]={source,offset};
    }
    void Apply(std::unordered_map<Mtx*,MtxF>& matrices,Vec3f eye) const {
        if(!Finite(eye)) return;
        for(const auto& [address,entry]:entries) {
            auto [it,inserted]=matrices.try_emplace(address,entry.source);
            auto& matrix=it->second;
            matrix.xw=eye.x+entry.offset.x;
            matrix.yw=eye.y+entry.offset.y;
            matrix.zw=eye.z+entry.offset.z;
        }
    }
};
}
