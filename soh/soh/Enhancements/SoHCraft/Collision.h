#pragma once
#include "Coordinates.h"
#include "Protocol.h"
#include <vector>
#include <algorithm>
#include <cstring>

namespace sohcraft {
inline bool PlayerCollisionPolygon(std::uint16_t flagsVia) {
    // z_bgcheck.c: xpFlags bit 1 excludes entities; bit 2 only excludes
    // projectiles. Fences and burnable wall webs can ignore projectiles while
    // still stopping Link, so Steve must keep those polygons too.
    return (flagsVia & (2u << 13)) == 0;
}
struct RegionKey {
    int x, y, z;
    auto operator<=>(const RegionKey&) const = default;
};
inline bool Overlaps(const proto::ColTri& t, RegionKey key) {
    for (int axis = 0; axis < 3; ++axis) {
        float lo = std::min({t.v[axis], t.v[axis+3], t.v[axis+6]});
        float hi = std::max({t.v[axis], t.v[axis+3], t.v[axis+6]});
        int cell = axis == 0 ? key.x : axis == 1 ? key.y : key.z;
        // Include boundary triangles in both neighbours, including negative coordinates.
        if (hi < cell * 8.0f || lo > cell * 8.0f + 8.0f) return false;
    }
    return true;
}
inline std::vector<std::uint8_t> TrianglePacket(const std::vector<proto::ColTri>& tris, RegionKey key, unsigned epoch) {
    proto::ColRegion hdr{key.x*8, key.y*8, key.z*8, key.x*8+7, key.y*8+7, key.z*8+7, epoch, 0};
    std::vector<std::uint8_t> bytes(sizeof(hdr));
    for (const auto& tri : tris) {
        if (!Overlaps(tri, key)) continue;
        size_t at = bytes.size();
        bytes.resize(at + sizeof(tri));
        std::memcpy(bytes.data() + at, &tri, sizeof(tri));
        ++hdr.count;
    }
    std::memcpy(bytes.data(), &hdr, sizeof(hdr));
    return bytes;
}
}
