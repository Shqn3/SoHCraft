#include "BlockRenderer.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <limits>
// The harness inspects generated lists; unused game drawing entry points are stubbed.
extern "C" {
void gSPVertex(Gfx* g,uintptr_t v,int n,int start) { __gSPVertex(g,v,n,start); }
void gSPDisplayList(Gfx*,Gfx*) {}
void FrameInterpolation_RecordOpenChild(const void*,int) {}
void FrameInterpolation_RecordCloseChild() {}
void Graph_OpenDisps(Gfx**,GraphicsContext*,const char*,s32) {}
void Graph_CloseDisps(Gfx**,GraphicsContext*,const char*,s32) {}
void Gfx_SetupDL_25Opa(GraphicsContext*) {}
void Matrix_Translate(f32,f32,f32,u8) {}
Mtx* Matrix_NewMtx(GraphicsContext*,char*,s32) { return nullptr; }
void guTranslate(Mtx*,f32,f32,f32) {}
Mtx* Matrix_MtxFToMtx(MtxF* src,Mtx* dest) { std::memcpy(dest,src,sizeof(MtxF));return dest; }
}
namespace sohcraft {
struct RendererTest {
    static void Run() {
        BlockRenderer r;
        assert(!r.HasAvatar());
        std::vector<std::uint8_t> bytes(8+16*16*4);
        proto::RenAtlas a{16,16};std::memcpy(bytes.data(),&a,8);
        for(unsigned i=8;i<bytes.size();i+=4) {bytes[i]=255;bytes[i+1]=0;bytes[i+2]=0;bytes[i+3]=255;}
        r.Message(proto::kRenAtlas,bytes.data(),unsigned(bytes.size()));
        BlockRenderer::Mesh m;
        m.relative=true;
        m.source={{0,0,0,0,0,0xffffffff,0,1},{1,0,0,1,0,0xffffffff,0,1},{1,1,0,1,1,0xffffffff,0,1}};
        r.Build(m,0);assert(m.faces.size()==1);
        auto tile=m.faces[0].tile;assert(tile->w==16 && tile->h==16 && tile->pixels[0]==255);
        assert(m.faces[1-1].vertices[1].v.tc[0]==16*32);
        bool fogCycle=false,load32=false,combinePass=false,fogMode=false;
        Gfx cycle{},combine{},mode{};
        gDPSetCycleType(&cycle,G_CYC_2CYCLE);
        gDPSetCombineLERP(&combine,TEXEL0,0,SHADE,0,TEXEL0,0,PRIMITIVE,0,0,0,0,COMBINED,0,0,0,COMBINED);
        gDPSetRenderMode(&mode,G_RM_FOG_SHADE_A,G_RM_AA_ZB_TEX_EDGE2);
        for(auto& c:m.commands) {
            unsigned op=c.words.w0>>24;
            if(c.words.w0==cycle.words.w0 && c.words.w1==cycle.words.w1) fogCycle=true;
            if(c.words.w0==combine.words.w0 && c.words.w1==combine.words.w1) combinePass=true;
            if(c.words.w0==mode.words.w0 && c.words.w1==mode.words.w1) fogMode=true;
            if(op==G_SETTIMG && ((c.words.w0>>19)&3)==G_IM_SIZ_32b) load32=true;
        }
        assert(fogCycle && combinePass && fogMode && load32);
        BlockRenderer::Mesh translucent;translucent.relative=true;translucent.source=m.source;
        for(auto& v:translucent.source){v.flags=2;v.color=0x80ffffff;}
        r.Build(translucent,0);
        Gfx fade{},blend{};gDPSetPrimColor(&fade,0,0,255,255,255,128);gDPSetRenderMode(&blend,G_RM_FOG_SHADE_A,G_RM_AA_ZB_XLU_SURF2);
        bool fading=false,blended=false;
        for(auto c:translucent.commands){
            fading|=c.words.w0==fade.words.w0 && c.words.w1==fade.words.w1;
            blended|=c.words.w0==blend.words.w0 && c.words.w1==blend.words.w1;
        }
        assert(fading && blended); // sprite opacity is independent of fog's shade alpha
        // Original Zelda materials keep opaque/blended modes and request bilinear
        // filtering without smoothing Minecraft's ordinary nearest-filtered textures.
        BlockRenderer::Mesh original;original.relative=true;original.source=m.source;
        for(auto& v:original.source)v.flags=4;
        r.Build(original,0);assert(original.faces.size()==1);
        assert(original.faces[0].filtered && !original.faces[0].cutout && !original.faces[0].translucent);
        assert(original.faces[0].tile!=tile && original.faces[0].tile->filtered);
        Gfx smooth{},opaque{};gDPSetTextureFilter(&smooth,G_TF_BILERP);gDPSetRenderMode(&opaque,G_RM_FOG_SHADE_A,G_RM_AA_ZB_OPA_SURF2);
        bool smoothFound=false,opaqueFound=false;
        for(auto c:original.commands){smoothFound|=c.words.w0==smooth.words.w0&&c.words.w1==smooth.words.w1;opaqueFound|=c.words.w0==opaque.words.w0&&c.words.w1==opaque.words.w1;}
        assert(smoothFound && opaqueFound);
        // Row alignment pads the last texel rather than stretching/resampling a crop.
        auto& padded=*original.faces[0].tile;padded.x=1;padded.y=0;padded.sourceW=3;padded.sourceH=1;padded.w=4;padded.h=1;
        r.textures[0].pixels[4]=17;r.textures[0].pixels[8]=33;r.textures[0].pixels[12]=55;
        r.Refresh(padded);assert(padded.pixels[0]==17 && padded.pixels[4]==33 && padded.pixels[8]==55 && padded.pixels[12]==55);
        for(int i=0;i<5000;++i)r.tiles[{999,i,0,1,1,true,false}]=std::make_shared<BlockRenderer::Tile>();
        r.PruneTiles();assert(r.tiles.size()==4096);
        assert(r.tiles.contains({0,0,0,16,16,false,false})); // still held by a live mesh
        std::cout<<"PASS: original material filtering, opaque mode, independent cache and padded crops\n";
        // A moving reflection shares one full-resolution texture across all
        // triangles and poses, with no crop uploads or command rebuilds.
        BlockRenderer reflections;
        std::vector<std::uint8_t> material(sizeof(proto::RenTexture)+66*34*4);proto::RenTexture image{1,66,34,0};
        std::memcpy(material.data(),&image,sizeof(image));
        for(unsigned i=sizeof(image);i<material.size();++i)material[i]=std::uint8_t(i);
        reflections.Message(proto::kRenTexture,material.data(),unsigned(material.size()));
        auto reflected=m.source;for(auto& v:reflected)v.flags=128|4|(7<<4);
        std::vector<std::uint8_t> reflectedPacket(24+96);proto::RenAvatar reflectedHeader{1,3};proto::RenBatch reflectedBatch{1,0,3,0};
        std::memcpy(reflectedPacket.data(),&reflectedHeader,8);std::memcpy(reflectedPacket.data()+8,&reflectedBatch,16);
        std::memcpy(reflectedPacket.data()+24,reflected.data(),96);
        reflections.Message(proto::kRenAvatar,reflectedPacket.data(),unsigned(reflectedPacket.size()));reflections.Present(0,{0,0,0},true);
        assert(reflections.avatar.faces.size()==1);
        auto full=reflections.avatar.faces[0].tile;auto* reflectionCommands=reflections.avatar.commands.data();auto* reflectionVertices=reflections.avatar.drawVertices.data();
        assert(full->fullTexture && full->w==68 && full->h==34 && !full->dirty);
        // LOADTILE avoids LOADBLOCK's 12-bit pixel-count limit on large materials.
        unsigned fullLoads=0;for(auto c:reflections.avatar.commands)fullLoads+=(c.words.w0>>24)==G_LOADTILE;assert(fullLoads==1);
        assert(full->pixels[(65+33*68)*4]==material[sizeof(image)+(65+33*66)*4]);
        assert(full->pixels[(67+33*68)*4]==full->pixels[(65+33*68)*4]);
        for(int i=0;i<1000;++i) {
            reflected[0].u=float(i%997)/997;reflected[0].v=float(i%991)/991;
            std::memcpy(reflectedPacket.data()+24,reflected.data(),96);
            reflections.Message(proto::kRenAvatar,reflectedPacket.data(),unsigned(reflectedPacket.size()));
            assert(reflections.avatar.poseDirty && reflections.avatar.revision==reflections.revision);
            reflections.Present(0,{0,0,0},true);
            assert(reflections.tiles.size()==1 && reflections.avatar.faces[0].tile==full && !full->dirty);
            assert(reflections.avatar.commands.data()==reflectionCommands && reflections.avatar.drawVertices.data()==reflectionVertices);
            assert(reflections.avatar.drawVertices[0].v.tc[0]==std::lround((reflected[0].u*66-.5)*32));
            assert(reflections.avatar.drawVertices[0].v.tc[1]==std::lround((reflected[0].v*34-.5)*32));
            for(auto c:reflections.frameCommands)assert((c.words.w0>>24)!=G_INVALTEXCACHE);
        }
        auto priorUV=reflections.avatar.source[0].u;reflected[0].u=std::numeric_limits<float>::quiet_NaN();
        std::memcpy(reflectedPacket.data()+24,reflected.data(),96);reflections.Message(proto::kRenAvatar,reflectedPacket.data(),unsigned(reflectedPacket.size()));
        assert(reflections.avatar.source[0].u==priorUV);
        reflections.Message(proto::kRenTexture,material.data(),unsigned(material.size()));reflections.Present(0,{0,0,0},true);
        assert(reflections.avatar.faces[0].tile!=full);
        for(auto& v:reflected){v.u=.25f;v.flags=128|4|256|512|2|(7<<4);}
        std::memcpy(reflectedPacket.data()+24,reflected.data(),96);
        reflections.Message(proto::kRenAvatar,reflectedPacket.data(),unsigned(reflectedPacket.size()));reflections.Present(0,{0,0,0},true);
        assert(reflections.avatar.faces[0].decal && reflections.avatar.faces[0].cullBack);
        Gfx decalMode{},culling{};gDPSetRenderMode(&decalMode,G_RM_FOG_SHADE_A,G_RM_AA_ZB_XLU_DECAL2);gSPGeometryMode(&culling,G_CULL_BACK,G_CULL_BACK);
        bool decalFound=false,cullFound=false;
        for(auto c:reflections.avatar.commands){decalFound|=c.words.w0==decalMode.words.w0&&c.words.w1==decalMode.words.w1;cullFound|=c.words.w0==culling.words.w0&&c.words.w1==culling.words.w1;}
        assert(decalFound && cullFound);
        std::cout<<"PASS: 1000 reflection poses reuse full textures/display lists, update UVs, preserve aligned pixels and reject invalid UVs\n";
        unsigned revision=r.revision;
        std::vector<std::uint8_t> region(16+4);proto::RenAtlasRegion h{0,0,1,1};std::memcpy(region.data(),&h,16);
        region[16]=0;region[17]=255;region[18]=0;region[19]=255;
        r.Message(proto::kRenAtlasRegion,region.data(),unsigned(region.size()));
        assert(r.revision==revision && tile->pixels[0]==0 && tile->pixels[1]==255 && tile->dirty);
        auto faces=m.faces.data();assert(m.revision==revision && m.faces.data()==faces);
        proto::RenAtlasRegion bad{17,0,1,1};std::memcpy(region.data(),&bad,16);
        r.Message(proto::kRenAtlasRegion,region.data(),unsigned(region.size()));assert(tile->pixels[1]==255);
        std::vector<std::uint8_t> dynamic(8+16+3*32);proto::RenAvatar av{1,3};proto::RenBatch b{0,0,3,0};
        std::memcpy(dynamic.data(),&av,8);std::memcpy(dynamic.data()+8,&b,16);std::memcpy(dynamic.data()+24,m.source.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));r.Build(r.avatar,0);assert(r.avatar.faces.size()==1 && r.HasAvatar());
        b.count=6;std::memcpy(dynamic.data()+8,&b,16);r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));assert(r.avatar.source.size()==3);
        auto* root=r.frameRoot.data();
        r.Present(0,{0,0,0},true);assert(r.AvatarMatrix()!=nullptr && (root[0].words.w0>>24)==G_DL);
        // A second display present, with no Zelda draw/tick, must use the new pose.
        b.count=3;std::memcpy(dynamic.data()+8,&b,16);
        auto pose=m.source;pose[0].x=2;std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));r.Present(0,{1,0,0},true);
        assert(r.avatar.faces[0].vertices[0].v.ob[0]==2*proto::kUnitsPerBlock*BlockRenderer::DynamicScale && r.frameRoot.data()==root);
        auto* poseCommands=r.avatar.commands.data();auto* poseVertices=r.avatar.drawVertices.data();
        // Small rotations/positions must survive below one native world unit.
        // Their material and command addresses stay stable as the pose changes.
        pose[0].x=2.01f;std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));r.Present(0,{1,0,0},true);
        assert(r.avatar.commands.data()==poseCommands && r.avatar.drawVertices.data()==poseVertices);
        assert(r.avatar.faces[0].vertices[0].v.ob[0]==643);
        MtxF transform{};std::memcpy(&transform,r.AvatarMatrix(),sizeof(transform));
        assert(transform.xx==0.125f && transform.yy==0.125f && transform.zz==0.125f && transform.xw==1);
        // Pose tint/light changes reuse the layout and update the packed vertex buffer.
        pose[0].color=0xff0080ff;pose[0].light=15;std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));r.Present(0,{0,0,0},true);
        assert(r.avatar.commands.data()==poseCommands && r.avatar.drawVertices.data()==poseVertices);
        assert(r.avatar.drawVertices[0].v.cn[0]==255 && r.avatar.drawVertices[0].v.cn[1]==128 && r.avatar.drawVertices[0].v.cn[2]==0);
        // A changed UV layout requires new materials; an invalid pose is ignored.
        pose[0].u=0.25f;std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));assert(r.avatar.revision==0);
        r.Present(0,{0,0,0},true);
        pose[0].x=std::numeric_limits<float>::quiet_NaN();std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));assert(std::isfinite(r.avatar.source[0].x));
        pose[0].x=2;pose[0].u=0;std::memcpy(dynamic.data()+24,pose.data(),96);
        r.Hide();assert((root[0].words.w0>>24)==G_ENDDL && r.AvatarMatrix()==nullptr);
        // Scene teardown keeps the Zelda branch address valid; resending the atlas
        // and the pose brings its textures and geometry back in the next area.
        r.Clear();assert(r.textures.empty() && (root[0].words.w0>>24)==G_ENDDL && !r.HasAvatar());
        r.Message(proto::kRenAtlas,bytes.data(),unsigned(bytes.size()));
        r.Message(proto::kRenAvatar,dynamic.data(),unsigned(dynamic.size()));r.Present(1,{0,0,0},true);
        assert(r.avatar.faces.size()==1 && r.frameRoot.data()==root && r.AvatarMatrix()!=nullptr);
        std::vector<std::uint8_t> sceneBytes(32+16+96);proto::RenScene sc{0,0,0,1,3};
        std::memcpy(sceneBytes.data(),&sc,32);std::memcpy(sceneBytes.data()+32,&b,16);std::memcpy(sceneBytes.data()+48,pose.data(),96);
        r.Message(proto::kRenScene,sceneBytes.data(),unsigned(sceneBytes.size()));r.Present(0,{0,0,0},false);
        assert(r.scene.faces.size()==1 && r.AvatarMatrix()==nullptr);
        BlockRenderer::Mesh grouped;grouped.relative=true;
        for(int i=0;i<120;++i)grouped.source.insert(grouped.source.end(),m.source.begin(),m.source.end());
        r.Build(grouped,0);
        unsigned textureLoads=0,vertexLoads=0,triangleCommands=0;
        for(auto command:grouped.commands) {
            textureLoads+=(command.words.w0>>24)==G_LOADBLOCK;
            if((command.words.w0>>24)==G_VTX) {++vertexLoads;assert(((command.words.w0>>12)&255)<=30);}
            triangleCommands+=(command.words.w0>>24)==G_TRI2;
        }
        assert(grouped.faces.size()==120 && textureLoads==1 && vertexLoads==12 && triangleCommands==60);
        // Reordering opaque materials must not reorder translucent triangles.
        for(size_t i=0;i<grouped.source.size();++i)grouped.source[i].flags=(i/3)%2 ? 2 : 1;
        r.Build(grouped,0);
        unsigned previous=0;bool first=true;
        for(auto& face:grouped.faces)if(face.translucent) {assert(first || face.sourceIndex>previous);first=false;previous=face.sourceIndex;}
        // Cached block geometry must react to scene lighting without a mesh resend.
        auto& block=r.meshes[{0,0,0}];block.source=m.source;
        for(auto& v:block.source){v.color=0xff4080ff;v.flags=1|(2<<4);}
        static PlayState play{};LightInfo sun{},torch{};LightNode sunNode{},torchNode{};
        play.lightCtx.ambientColor[0]=32;play.lightCtx.ambientColor[1]=16;play.lightCtx.ambientColor[2]=8;
        sun.type=LIGHT_DIRECTIONAL;sun.params.dir.y=127;
        sun.params.dir.color[0]=128;sun.params.dir.color[1]=64;sun.params.dir.color[2]=32;
        sunNode.info=&sun;play.lightCtx.listHead=&sunNode;
        play.lightCtx.fogColor[0]=60;play.lightCtx.fogColor[1]=80;play.lightCtx.fogColor[2]=100;play.lightCtx.fogNear=950;
        r.Present(0,{0,0,0},true,&play);
        auto* cachedFaces=block.faces.data();auto* cachedCommands=block.commands.data();
        auto& v=block.faces[0].vertices[0].v;
        assert(v.cn[0]==160 && v.cn[1]==40 && v.cn[2]==10 && v.cn[3]==255);
        Gfx fogColor{},fogPosition{};gDPSetFogColor(&fogColor,60,80,100,0);gSPFogPosition(&fogPosition,950,1000);
        auto contains=[&](Gfx expected){for(auto c:r.frameCommands)if(c.words.w0==expected.words.w0 && c.words.w1==expected.words.w1)return true;return false;};
        assert(contains(fogColor) && contains(fogPosition));
        torch.type=LIGHT_POINT_GLOW;torch.params.point.y=40;torch.params.point.radius=100;torch.params.point.color[0]=255;
        torchNode.info=&torch;sunNode.next=&torchNode;
        r.Present(0,{0,0,0},true,&play);assert(v.cn[0]==255 && v.cn[1]==40);
        torch.params.point.x=1000;r.Present(0,{0,0,0},true,&play);assert(v.cn[0]==160);
        sun.params.dir.color[0]=sun.params.dir.color[1]=sun.params.dir.color[2]=0;
        r.Present(0,{0,0,0},true,&play);assert(v.cn[0]==32 && v.cn[1]==8 && v.cn[2]==2);
        assert(block.faces.data()==cachedFaces && block.commands.data()==cachedCommands);
        block.faces[0].blockLight[0]=15;r.Present(0,{0,0,0},true,&play);
        assert(v.cn[0]==255 && v.cn[1]==128 && v.cn[2]==64); // emissive light keeps the original tint
        // Avatar normals come from its posed triangles and face the viewing side.
        auto& avatar=r.avatar;avatar.source=m.source;
        for(auto& src:avatar.source){src.flags=1|(7<<4);src.light=0;src.color=0xffffffff;}
        avatar.revision=0;play.view.eye.z=200;sun.params.dir.y=0;sun.params.dir.z=127;sun.params.dir.color[2]=128;
        r.Present(0,{0,0,0},true,&play);
        assert(avatar.faces[0].vertices[0].v.cn[2]==136);
        r.Present(0,{0,0,400},true,&play); // the opposite side of the same face
        assert(avatar.faces[0].vertices[0].v.cn[2]==8);
        play.lightCtx.fogNear=1000;r.Present(0,{0,0,0},false,&play);
        gSPFogFactor(&fogPosition,0,0);assert(contains(fogPosition));
        play.lightCtx.fogNear=-1;r.Present(0,{0,0,0},false,&play);
        gSPFogFactor(&fogPosition,0,255);assert(contains(fogPosition));
        // Inventory uses a separate bounded mesh, fixed local transform and studio
        // lighting; changing world pose/fog never changes its geometry or colors.
        b.count=3;std::memcpy(dynamic.data()+8,&b,16);
        std::memcpy(dynamic.data()+24,m.source.data(),96);
        assert(!r.HasInventoryAvatar());
        r.Message(proto::kRenInventoryAvatar,dynamic.data(),unsigned(dynamic.size()));
        r.Present(0,{300,500,-600},false,&play);
        assert(r.HasInventoryAvatar() && r.inventoryAvatar.faces.size()==1);
        auto* portraitRoot=r.inventoryRoot.data();auto* portraitList=r.inventoryAvatar.commands.data();
        auto portraitVertex=r.inventoryAvatar.drawVertices[0];auto worldVertex=r.avatar.drawVertices[0];
        MtxF portraitMatrix;std::memcpy(&portraitMatrix,&r.inventoryTransform,sizeof(portraitMatrix));
        assert(portraitMatrix.xx<0 && portraitMatrix.yy>0 && std::isfinite(portraitMatrix.xw));
        assert(portraitVertex.v.cn[0]>=210 && portraitVertex.v.cn[3]==255);
        play.lightCtx.ambientColor[0]=0;play.lightCtx.fogNear=10;
        r.Present(0,{-800,0,900},true,&play);
        assert(r.inventoryRoot.data()==portraitRoot && r.inventoryAvatar.commands.data()==portraitList);
        assert(!std::memcmp(&portraitVertex,&r.inventoryAvatar.drawVertices[0],sizeof(Vtx)));
        assert(r.avatar.source[0].x!=r.inventoryAvatar.source[0].x || r.avatar.source[0].flags!=r.inventoryAvatar.source[0].flags);
        b.count=6;std::memcpy(dynamic.data()+8,&b,16);
        r.Message(proto::kRenInventoryAvatar,dynamic.data(),unsigned(dynamic.size()));
        assert(r.inventoryAvatar.source.size()==3); // invalid batch cannot replace it
        r.Hide();assert((portraitRoot[0].words.w0>>24)==G_ENDDL);
        proto::RenAvatar empty{};r.Message(proto::kRenInventoryAvatar,reinterpret_cast<const uint8_t*>(&empty),sizeof(empty));
        r.Present(0,{},false);assert(!r.HasInventoryAvatar() && (portraitRoot[0].words.w0>>24)==G_ENDDL);
        r.Clear();assert(!r.HasInventoryAvatar() && r.inventoryRoot.data()==portraitRoot);
        std::cout<<"PASS: independent inventory avatar transport, bounded portrait, studio lighting, stable branches, invalid packets and teardown\n";
        std::cout<<"PASS: scene ambient/directional/point lighting, tint and emission, posed avatar normals, live fog, texture/pass-through material, per-present updates and scene resets\n";
    }
};
}
int main() { sohcraft::RendererTest::Run(); }
