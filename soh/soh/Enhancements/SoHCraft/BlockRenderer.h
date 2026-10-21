#pragma once
#ifdef _WIN32
#include "Coordinates.h"
#include "Protocol.h"
#include <z64.h>
#include <map>
#include <tuple>
#include <memory>
#include <vector>
#include <array>

namespace sohcraft {
class BlockRenderer {
public:
    BlockRenderer() { Hide(); }
    void Message(unsigned type, const std::uint8_t* data, unsigned bytes);
    // Zelda's 20 Hz list retains only this stable branch. Its contents are
    // replaced before each synchronous graphics present, including interpolation.
    void Attach(PlayState* play);
    void Present(std::uint32_t world, Point feet, bool showAvatar, const PlayState* play=nullptr);
    void Hide();
    void Clear();
    Mtx* AvatarMatrix() const { return avatarMatrix; }
    bool HasInventoryAvatar() const { return !inventoryAvatar.faces.empty() && !textures.empty(); }
    bool AttachInventoryAvatar(PlayState* play);

    static constexpr float DynamicScale = 8.0f;
    static constexpr float AvatarMatrixScale() { return 1.0f/DynamicScale; }
    bool HasAvatar() const { return !avatar.source.empty() && !textures.empty(); }
private:
    friend struct RendererTest;
    struct Texture { unsigned width=0, height=0; std::vector<std::uint8_t> pixels; };
    struct Tile {
        unsigned texture; int x,y,sourceW,sourceH,w,h;
        bool dirty=true;
        bool filtered=false;
        bool fullTexture=false;
        std::vector<std::uint8_t> pixels;
    };
    struct Face {
        std::shared_ptr<Tile> tile;
        Vtx vertices[3]{};
        Point normal{};
        std::array<std::uint32_t,3> colors{}, blockLight{};
        bool translucent=false, cutout=false, filtered=false, faceNormal=false, cullBack=false, decal=false;
        unsigned sourceIndex=0;
    };
    struct Mesh {
        proto::RenSection header{};
        Point origin{};
        bool relative=false;
        std::vector<proto::RenVertex> source;
        std::vector<unsigned> textures;
        std::vector<Face> faces;
        std::vector<Gfx> commands;
        std::vector<Vtx> drawVertices;
        bool poseDirty=false;
        unsigned revision=0, world=~0u;
    };
    std::map<std::tuple<int,int,int>, Mesh> meshes;
    std::map<std::tuple<unsigned,int,int,int,int,bool,bool>, std::shared_ptr<Tile>> tiles;
    std::map<unsigned,Texture> textures;
    Mesh avatar, scene, inventoryAvatar;
    std::array<Gfx,5> inventoryRoot{};
    Mtx inventoryTransform{};
    void PrepareInventoryAvatar(unsigned world);
    std::array<Gfx,2> frameRoot{};
    std::vector<Gfx> frameCommands;
    Mtx identityTransform{}, sceneTransform{}, avatarTransform{};
    Mtx* avatarMatrix=nullptr;
    struct Environment {
        std::array<std::uint8_t,3> ambient{255,255,255}, fog{};
        std::array<LightInfo,32> lights{};
        unsigned lightCount=0;
        Point eye{};
        int fogNear=1000;
    } environment;
    unsigned revision=1;
    void Build(Mesh& mesh, unsigned world);
    void UpdatePose(Mesh& mesh);
    bool PoseFace(Mesh& mesh, Face& face, unsigned world);
    void Refresh(Tile& tile);
    bool FullTexture(unsigned texture,unsigned flags) const;
    void PruneTiles();
    void SnapshotEnvironment(const PlayState* play);
    void Relight(Mesh& mesh, Point offset);
    void Dynamic(Mesh& mesh, const std::uint8_t* data, unsigned bytes, unsigned headerBytes, unsigned batches, unsigned vertices);
};
}
#endif
