#pragma once
#include "Coordinates.h"
#include "Protocol.h"
#include <z64.h>
#include <map>
#include <tuple>
#include <vector>

namespace sohcraft {
class BlockCollision {
    friend struct BlockCollisionTest;
    std::map<std::tuple<int,int,int>,std::vector<proto::CollisionBox>> sections;
    std::vector<Vec3s> vertices;
    std::vector<CollisionPoly> polygons;
    CollisionHeader header{};
    SurfaceType surface{};CamData camera{};
    DynaPolyActor actor{};
    PlayState* owner=nullptr;
    int bgId=-1;bool dirty=true;
    static void Merge(std::vector<proto::CollisionBox>& boxes);
    unsigned Build(unsigned world,Point player,unsigned vertexBudget,unsigned polyBudget);
    void Detach(PlayState* play);
public:
    void Message(unsigned type,const std::uint8_t* data,unsigned bytes);
    void ResetPackets() { sections.clear();dirty=true; }
    void Clear(PlayState* play);
    void Update(PlayState* play,unsigned world);
    bool Owns(const Actor* candidate) const { return candidate==&actor.actor; }
};
}
