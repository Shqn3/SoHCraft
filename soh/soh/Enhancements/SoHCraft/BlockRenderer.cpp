#ifdef _WIN32
#include "BlockRenderer.h"
#include "soh/frame_interpolation.h"
#include <algorithm>
#include <cstring>
extern "C" {
#include "functions.h"
#include "macros.h"
}

namespace sohcraft {
namespace {
Point Normalize(Point n) {
    double length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
    return length>1e-8 ? Point{n.x/length,n.y/length,n.z/length} : Point{};
}
double Dot(Point a,Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
unsigned Alpha(const std::array<std::uint32_t,3>& colors) { return ((colors[0]>>24)+(colors[1]>>24)+(colors[2]>>24))/3; }
void Transform(Mtx& matrix,Point p,float scale) {
    MtxF m{};m.xx=m.yy=m.zz=scale;m.ww=1;m.xw=p.x;m.yw=p.y;m.zw=p.z;
    Matrix_MtxFToMtx(&m,&matrix);
}
}

void BlockRenderer::SnapshotEnvironment(const PlayState* play) {
    environment={};
    if(!play) return;
    const auto& ctx=play->lightCtx;
    std::copy_n(ctx.ambientColor,3,environment.ambient.begin());
    std::copy_n(ctx.fogColor,3,environment.fog.begin());
    environment.fogNear=ctx.fogNear;
    environment.eye={play->view.eye.x,play->view.eye.y,play->view.eye.z};
    for(auto* node=ctx.listHead;node && environment.lightCount<environment.lights.size();node=node->next)
        if(node->info) environment.lights[environment.lightCount++]=*node->info;
}

void BlockRenderer::Relight(Mesh& mesh,Point offset) {
    double scale=mesh.relative ? DynamicScale : 1.0;
    size_t index=0;
    for(auto& face:mesh.faces) {
        Point normal=face.normal;
        if(face.faceNormal) {
            const auto& v=face.vertices[0].v;
            Point fromEye{v.ob[0]/scale+offset.x-environment.eye.x,v.ob[1]/scale+offset.y-environment.eye.y,v.ob[2]/scale+offset.z-environment.eye.z};
            if(Dot(normal,fromEye)>0) normal={-normal.x,-normal.y,-normal.z};
        }
        bool hasNormal=Dot(normal,normal)>0.5;
        std::array<double,3> directional{};
        for(int c=0;c<3;++c) directional[c]=environment.ambient[c];
        for(unsigned i=0;i<environment.lightCount;++i) {
            const auto& light=environment.lights[i];
            if(light.type!=LIGHT_DIRECTIONAL) continue;
            const auto& d=light.params.dir;
            double strength=hasNormal ? std::max(0.0,Dot(normal,Normalize({double(d.x),double(d.y),double(d.z)}))) : 0.75;
            for(int c=0;c<3;++c) directional[c]+=d.color[c]*strength;
        }
        for(int k=0;k<3;++k) {
            auto& v=face.vertices[k].v;
            auto lightColor=directional;
            for(unsigned i=0;i<environment.lightCount;++i) {
                const auto& light=environment.lights[i];
                if(light.type!=LIGHT_POINT_NOGLOW && light.type!=LIGHT_POINT_GLOW) continue;
                const auto& p=light.params.point;
                if(p.radius<=0) continue;
                Point delta{p.x-(v.ob[0]/scale+offset.x),p.y-(v.ob[1]/scale+offset.y),p.z-(v.ob[2]/scale+offset.z)};
                double distanceSquared=Dot(delta,delta),radiusSquared=double(p.radius)*p.radius;
                if(distanceSquared>=radiusSquared) continue;
                // Match Zelda's point-light falloff; sample each Minecraft vertex in world space.
                double strength=(1-distanceSquared/radiusSquared)*(hasNormal ? std::max(0.0,Dot(normal,Normalize(delta))) : 0.75);
                for(int c=0;c<3;++c) lightColor[c]+=p.color[c]*strength;
            }
            // Minecraft block light preserves torches and emissive models in dark Zelda rooms.
            double emission=std::min(face.blockLight[k],15u)/15.0;
            for(int c=0;c<3;++c) {
                double shade=std::clamp(std::max(lightColor[c]/255.0,emission),0.0,1.0);
                v.cn[c]=std::uint8_t(std::lround(((face.colors[k]>>(8*c))&255)*shade));
            }
            v.cn[3]=std::uint8_t(face.colors[k]>>24);
            mesh.drawVertices[index++]=face.vertices[k];
        }
    }
}

void BlockRenderer::Hide() { gSPEndDisplayList(frameRoot.data()); gSPEndDisplayList(inventoryRoot.data()); avatarMatrix=nullptr; }
void BlockRenderer::Clear() { Hide(); meshes.clear(); tiles.clear(); textures.clear(); avatar={}; scene={}; inventoryAvatar={}; frameCommands.clear(); ++revision; }

void BlockRenderer::Refresh(Tile& t) {
    auto it=textures.find(t.texture); if(it==textures.end()) return;
    auto& tex=it->second;
    if(t.x+t.sourceW>int(tex.width) || t.y+t.sourceH>int(tex.height)) return;
    t.pixels.resize(t.w*t.h*4);
    for(int py=0;py<t.h;++py) for(int px=0;px<t.w;++px)
        std::memcpy(t.pixels.data()+(py*t.w+px)*4,
                    tex.pixels.data()+((t.y+((t.filtered||t.fullTexture)?std::min(py,t.sourceH-1):py*t.sourceH/t.h))*tex.width+t.x+
                        ((t.filtered||t.fullTexture)?std::min(px,t.sourceW-1):px*t.sourceW/t.w))*4,4);
    t.dirty=true;
}

bool BlockRenderer::FullTexture(unsigned texture,unsigned flags) const {
    auto it=textures.find(texture);
    // LOADTILE preserves large images in Fast3D without LOADBLOCK's pixel-count
    // limit. Leave room for row alignment and signed 10.5 vertex coordinates.
    return (flags&128) && it!=textures.end() && it->second.width<=1020 && it->second.height<=1020;
}

void BlockRenderer::PruneTiles() {
    // Reflection UVs change with the view. Retain every tile referenced by a live
    // mesh, but bound the cache of crops left behind by earlier item poses.
    if(tiles.size()<=4096) return;
    for(auto it=tiles.begin();it!=tiles.end() && tiles.size()>4096;)
        if(it->second.use_count()==1) it=tiles.erase(it);else ++it;
}

void BlockRenderer::Dynamic(Mesh& mesh,const std::uint8_t* data,unsigned bytes,unsigned hdr,unsigned batches,unsigned vertices) {
    if(batches>4096 || vertices>200000 || vertices%3 ||
       std::uint64_t(hdr)+std::uint64_t(batches)*sizeof(proto::RenBatch)+std::uint64_t(vertices)*sizeof(proto::RenVertex)!=bytes) return;
    std::vector<unsigned> ids(vertices,0);
    for(unsigned i=0;i<batches;++i) {
        proto::RenBatch b; std::memcpy(&b,data+hdr+i*sizeof(b),sizeof(b));
        if(b.first>vertices || b.count>vertices-b.first || b.first%3 || b.count%3) return;
        std::fill(ids.begin()+b.first,ids.begin()+b.first+b.count,b.texture);
    }
    // Whole material textures also keep their display lists when reflection UVs
    // move. Atlas crops still rebuild when their UV bounds change.
    auto* incoming=reinterpret_cast<const proto::RenVertex*>(data+hdr+batches*sizeof(proto::RenBatch));
    bool same=mesh.relative && mesh.revision==revision && mesh.source.size()==vertices && mesh.textures==ids;
    for(unsigned i=0;same && i<vertices;++i) {
        const auto& a=mesh.source[i];const auto& b=incoming[i];
        same=((a.u==b.u && a.v==b.v) || FullTexture(ids[i],b.flags)) && a.flags==b.flags && (a.color>>24)==(b.color>>24);
    }
    for(unsigned i=0;i<vertices;++i) {
        const auto& v=incoming[i];
        if(!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || !std::isfinite(v.u) || !std::isfinite(v.v)) return;
        if(FullTexture(ids[i],v.flags) && (v.u<0 || v.u>1 || v.v<0 || v.v>1)) return;
    }
    mesh.source.resize(vertices); mesh.textures=std::move(ids);
    if(vertices) std::memcpy(mesh.source.data(),data+hdr+batches*sizeof(proto::RenBatch),vertices*sizeof(proto::RenVertex));
    mesh.relative=true;mesh.poseDirty=same;if(!same)mesh.revision=0;
}

void BlockRenderer::Message(unsigned type,const std::uint8_t* data,unsigned bytes) {
    if(type==proto::kRenClearAll) { Clear();return; }
    if(type==proto::kRenAtlas || type==proto::kRenTexture) {
        unsigned id=0,w,h,hdr;
        if(type==proto::kRenAtlas) {
            if(bytes<sizeof(proto::RenAtlas)) return;
            proto::RenAtlas a;std::memcpy(&a,data,sizeof(a));w=a.width;h=a.height;hdr=sizeof(a);
        } else {
            if(bytes<sizeof(proto::RenTexture)) return;
            proto::RenTexture a;std::memcpy(&a,data,sizeof(a));id=a.id;w=a.width;h=a.height;hdr=sizeof(a);
            if(!id || id>4096) return;
        }
        if(!w || !h || w>8192 || h>8192 || std::uint64_t(w)*h*4!=bytes-hdr) return;
        textures[id]={w,h,{data+hdr,data+bytes}};
        for(auto it=tiles.begin();it!=tiles.end();) {
            if(it->second->texture==id) it=tiles.erase(it);else ++it;
        }
        ++revision;
    } else if(type==proto::kRenAtlasRegion && bytes>=sizeof(proto::RenAtlasRegion)) {
        auto it=textures.find(0);if(it==textures.end()) return;
        auto& tex=it->second;
        proto::RenAtlasRegion r;std::memcpy(&r,data,sizeof(r));
        if(r.x>tex.width || r.y>tex.height || r.width>tex.width-r.x || r.height>tex.height-r.y || std::uint64_t(r.width)*r.height*4!=bytes-sizeof(r)) return;
        for(unsigned y=0;y<r.height;++y)
            std::memcpy(tex.pixels.data()+((r.y+y)*tex.width+r.x)*4,data+sizeof(r)+y*r.width*4,r.width*4);
        for(auto& [key,t]:tiles) if(!t->texture && t->x<int(r.x+r.width) && t->y<int(r.y+r.height) &&
            t->x+t->sourceW>int(r.x) && t->y+t->sourceH>int(r.y)) Refresh(*t);
    } else if(type==proto::kRenSection && bytes>=sizeof(proto::RenSection)) {
        proto::RenSection h;std::memcpy(&h,data,sizeof(h));
        if(h.vertexCount%3 || h.vertexCount>200000 || std::uint64_t(h.vertexCount)*sizeof(proto::RenVertex)!=bytes-sizeof(h)) return;
        auto key=std::make_tuple(h.sx,h.sy,h.sz);
        if(!h.vertexCount) { meshes.erase(key);return; }
        if(meshes.size()>=1024 && !meshes.contains(key)) return;
        auto& mesh=meshes[key];mesh.header=h;mesh.source.resize(h.vertexCount);
        std::memcpy(mesh.source.data(),data+sizeof(h),h.vertexCount*sizeof(proto::RenVertex));mesh.revision=0;
    } else if(type==proto::kRenInventoryAvatar && bytes>=sizeof(proto::RenAvatar)) {
        proto::RenAvatar h;std::memcpy(&h,data,sizeof(h));
        Dynamic(inventoryAvatar,data,bytes,sizeof(h),h.batchCount,h.vertexCount);
    } else if(type==proto::kRenAvatar && bytes>=sizeof(proto::RenAvatar)) {
        proto::RenAvatar h;std::memcpy(&h,data,sizeof(h));
        Dynamic(avatar,data,bytes,sizeof(h),h.batchCount,h.vertexCount);
    } else if(type==proto::kRenScene && bytes>=sizeof(proto::RenScene)) {
        proto::RenScene h;std::memcpy(&h,data,sizeof(h));
        if(!std::isfinite(h.originX) || !std::isfinite(h.originY) || !std::isfinite(h.originZ)) return;
        Dynamic(scene,data,bytes,sizeof(h),h.batchCount,h.vertexCount);scene.origin={h.originX,h.originY,h.originZ};
    }
}

bool BlockRenderer::PoseFace(Mesh& mesh,Face& face,unsigned world) {
    auto* src=mesh.source.data()+face.sourceIndex;
    unsigned normal=(src[0].flags>>4)&7;
    static constexpr Point normals[]={{0,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
    face.faceNormal=normal==7;
    if(normal<7)face.normal=normals[normal];
    else {
        Point a{src[1].x-src[0].x,src[1].y-src[0].y,src[1].z-src[0].z};
        Point b{src[2].x-src[0].x,src[2].y-src[0].y,src[2].z-src[0].z};
        face.normal=Normalize({a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x});
    }
    double scale=mesh.relative?DynamicScale:1.0;
    for(int k=0;k<3;++k) {
        Point p=mesh.relative?Point{src[k].x*proto::kUnitsPerBlock*scale,src[k].y*proto::kUnitsPerBlock*scale,src[k].z*proto::kUnitsPerBlock*scale}:
            ToZelda({double(mesh.header.sx)*16+src[k].x,double(mesh.header.sy)*16+src[k].y,double(mesh.header.sz)*16+src[k].z},world);
        if(!ValidZeldaPosition(p))return false;
        for(int c=0;c<3;++c)face.vertices[k].v.ob[c]=short(std::lround(c==0?p.x:c==1?p.y:p.z));
        face.colors[k]=src[k].color;face.blockLight[k]=src[k].light&255;
        if(face.tile->fullTexture) {
            const auto& tex=textures.at(face.tile->texture);
            face.vertices[k].v.tc[0]=short(std::lround((src[k].u*tex.width-(face.filtered?0.5:0))*32));
            face.vertices[k].v.tc[1]=short(std::lround((src[k].v*tex.height-(face.filtered?0.5:0))*32));
        }
    }
    return true;
}
void BlockRenderer::UpdatePose(Mesh& mesh) {
    for(auto& face:mesh.faces) if(!PoseFace(mesh,face,mesh.world)) {mesh.revision=0;return;}
    mesh.poseDirty=false;
}
void BlockRenderer::Build(Mesh& mesh,unsigned world) {
    mesh.faces.clear();mesh.commands.clear();mesh.faces.reserve(mesh.source.size()/3);
    for(size_t i=0;i<mesh.source.size();i+=3) {
        auto* src=mesh.source.data()+i;
        unsigned id=mesh.textures.empty()?0:mesh.textures[i];
        auto it=textures.find(id);if(it==textures.end()) continue;
        auto& tex=it->second;
        bool finite=true;
        for(int k=0;k<3;++k) finite &= std::isfinite(src[k].x) && std::isfinite(src[k].y) && std::isfinite(src[k].z) &&
            std::isfinite(src[k].u) && std::isfinite(src[k].v) && std::abs(src[k].u)<16 && std::abs(src[k].v)<16;
        if(!finite) continue;
        float minU=std::min({src[0].u,src[1].u,src[2].u}),maxU=std::max({src[0].u,src[1].u,src[2].u});
        float minV=std::min({src[0].v,src[1].v,src[2].v}),maxV=std::max({src[0].v,src[1].v,src[2].v});
        bool filtered=(src[0].flags&4)!=0;
        bool fullTexture=FullTexture(id,src[0].flags);
        int x=std::clamp(int(std::floor(minU*tex.width+0.001f))-(filtered?1:0),0,int(tex.width)-1);
        int y=std::clamp(int(std::floor(minV*tex.height+0.001f))-(filtered?1:0),0,int(tex.height)-1);
        int w=std::clamp(int(std::ceil(maxU*tex.width-0.001f))-x+(filtered?1:0),1,int(tex.width)-x);
        int h=std::clamp(int(std::ceil(maxV*tex.height-0.001f))-y+(filtered?1:0),1,int(tex.height)-y);
        if(fullTexture) { x=y=0;w=tex.width;h=tex.height; }
        auto key=std::make_tuple(id,x,y,w,h,filtered,fullTexture);auto& tile=tiles[key];
        if(!tile) {
            tile=std::make_shared<Tile>();tile->texture=id;tile->x=x;tile->y=y;tile->sourceW=w;tile->sourceH=h;
            // RGBA32's row stride is aligned to four pixels. Include it in UV scaling.
            tile->filtered=filtered;
            tile->fullTexture=fullTexture;
            tile->w=fullTexture?((w+3)&~3):std::min((w+3)&~3,32);tile->h=fullTexture?h:std::min(h,32);Refresh(*tile);
        }
        Face face{};face.tile=tile;face.translucent=(src[0].flags&2)!=0;face.cutout=(src[0].flags&1)!=0;face.filtered=filtered;face.sourceIndex=i;
        face.cullBack=(src[0].flags&512)!=0;face.decal=(src[0].flags&256)!=0;
        if(!PoseFace(mesh,face,world))continue;
        for(int k=0;k<3;++k) {
            if(!fullTexture) {
                face.vertices[k].v.tc[0]=short(std::lround(((src[k].u*tex.width-x)*(filtered?1.0:double(tile->w)/w)-(filtered?0.5:0))*32));
                face.vertices[k].v.tc[1]=short(std::lround(((src[k].v*tex.height-y)*(filtered?1.0:double(tile->h)/h)-(filtered?0.5:0))*32));
            }
            for(int c=0;c<4;++c) face.vertices[k].v.cn[c]=std::uint8_t(src[k].color>>(8*c));
            face.colors[k]=src[k].color;face.blockLight[k]=src[k].light&255;
        }
        if(finite) mesh.faces.push_back(std::move(face));
    }
    // Opaque faces can share texture setup and a 30-vertex load. Preserve the
    // submitted order of translucent faces, whose blending depends on order.
    auto key=[](const Face& f){auto& t=*f.tile;return std::tuple{t.texture,t.x,t.y,t.sourceW,t.sourceH,f.cutout,f.filtered,f.cullBack,f.decal,Alpha(f.colors)};};
    std::stable_sort(mesh.faces.begin(),mesh.faces.end(),[&](const Face& a,const Face& b){
        if(a.translucent!=b.translucent)return !a.translucent;
        return !a.translucent && key(a)<key(b);
    });
    mesh.drawVertices.resize(mesh.faces.size()*3);
    for(size_t i=0;i<mesh.faces.size();++i)std::copy_n(mesh.faces[i].vertices,3,mesh.drawVertices.data()+i*3);
    mesh.commands.resize(mesh.faces.size()*13+16);Gfx* p=mesh.commands.data();
    gDPPipeSync(p++);
    gSPClearGeometryMode(p++,G_LIGHTING|G_CULL_BACK|G_CULL_FRONT);
    gSPSetGeometryMode(p++,G_ZBUFFER|G_SHADE|G_SHADING_SMOOTH|G_FOG);
    // Fog uses the first blender cycle. Pass its textured result through cycle two,
    // rather than sampling an unbound texel1. Primitive alpha keeps particle fading
    // separate from shade alpha, which the RSP replaces with the fog factor.
    gDPSetCycleType(p++,G_CYC_2CYCLE);
    gDPSetTextureLUT(p++,G_TT_NONE);
    gDPSetTextureFilter(p++,G_TF_POINT);
    gDPSetCombineLERP(p++,TEXEL0,0,SHADE,0,TEXEL0,0,PRIMITIVE,0,0,0,0,COMBINED,0,0,0,COMBINED);
    gSPTexture(p++,0xFFFF,0xFFFF,0,G_TX_RENDERTILE,G_ON);
    for(size_t i=0;i<mesh.faces.size();) {
        auto& face=mesh.faces[i];size_t end=i+1;
        while(end<mesh.faces.size() && mesh.faces[end].tile==face.tile && mesh.faces[end].translucent==face.translucent && mesh.faces[end].cutout==face.cutout && mesh.faces[end].filtered==face.filtered && mesh.faces[end].cullBack==face.cullBack && mesh.faces[end].decal==face.decal && Alpha(mesh.faces[end].colors)==Alpha(face.colors))++end;
        gSPGeometryMode(p++,G_CULL_BACK,face.cullBack?G_CULL_BACK:0);
        gDPSetRenderMode(p++,G_RM_FOG_SHADE_A,face.decal?G_RM_AA_ZB_XLU_DECAL2:face.translucent?G_RM_AA_ZB_XLU_SURF2:face.cutout?G_RM_AA_ZB_TEX_EDGE2:G_RM_AA_ZB_OPA_SURF2);
        gDPSetTextureFilter(p++,face.filtered?G_TF_BILERP:G_TF_POINT);
        gDPSetPrimColor(p++,0,0,255,255,255,Alpha(face.colors));
        if(face.tile->fullTexture) {
            gDPLoadTextureTile(p++,face.tile->pixels.data(),G_IM_FMT_RGBA,G_IM_SIZ_32b,face.tile->w,face.tile->h,
                0,0,face.tile->w-1,face.tile->h-1,0,G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
        } else {
            gDPLoadTextureBlock(p++,face.tile->pixels.data(),G_IM_FMT_RGBA,G_IM_SIZ_32b,face.tile->w,face.tile->h,0,G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
        }
        while(i<end) {
            unsigned triangles=std::min<size_t>(10,end-i);
            gSPVertex(p++,reinterpret_cast<uintptr_t>(mesh.drawVertices.data()+i*3),triangles*3,0);
            unsigned t=0;
            for(;t+1<triangles;t+=2)gSP2Triangles(p++,t*3,t*3+1,t*3+2,0,t*3+3,t*3+4,t*3+5,0);
            if(t<triangles)gSP1Triangle(p++,t*3,t*3+1,t*3+2,0);
            i+=triangles;
        }
    }
    gSPEndDisplayList(p++);mesh.commands.resize(p-mesh.commands.data());mesh.revision=revision;mesh.world=world;mesh.poseDirty=false;
}

// Portrait geometry has its own pose, transform and lighting. Its stable branch is
// refreshed during presents, so interpolated native frames never retain freed lists.
void BlockRenderer::PrepareInventoryAvatar(unsigned world) {
    auto& mesh=inventoryAvatar;
    if(mesh.poseDirty)UpdatePose(mesh);
    if(mesh.revision!=revision || mesh.world!=world)Build(mesh,world);
    if(mesh.faces.empty())return;
    auto saved=environment;
    environment={};environment.ambient={210,210,210};environment.lightCount=1;
    auto& light=environment.lights[0];light.type=LIGHT_DIRECTIONAL;
    light.params.dir={60,80,-100,{45,45,45}};
    Relight(mesh,{});environment=saved;
    // Face the inventory camera, with a slight turn to show the arms and depth.
    constexpr double angle=3.141592653589793+.25;
    const double c=std::cos(angle),s=std::sin(angle);
    Point lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};
    for(const auto& v:mesh.drawVertices) {
        double x=c*v.v.ob[0]+s*v.v.ob[2],y=v.v.ob[1],z=-s*v.v.ob[0]+c*v.v.ob[2];
        lo.x=std::min(lo.x,x);hi.x=std::max(hi.x,x);
        lo.y=std::min(lo.y,y);hi.y=std::max(hi.y,y);
        lo.z=std::min(lo.z,z);hi.z=std::max(hi.z,z);
    }
    double scale=std::min(190.0/std::max(1.0,hi.x-lo.x),360.0/std::max(1.0,hi.y-lo.y));
    MtxF m{};m.xx=m.zz=c*scale;m.xz=s*scale;m.zx=-s*scale;m.yy=scale;m.ww=1;
    m.xw=-(lo.x+hi.x)*.5*scale;m.yw=-(lo.y+hi.y)*.5*scale;m.zw=-(lo.z+hi.z)*.5*scale;
    Matrix_MtxFToMtx(&m,&inventoryTransform);
    Gfx* p=inventoryRoot.data();
    gDPPipeSync(p++);gSPFogFactor(p++,0,0);
    gSPMatrix(p++,&inventoryTransform,G_MTX_MODELVIEW|G_MTX_LOAD|G_MTX_NOPUSH);
    __gSPDisplayList(p++,mesh.commands.data());gSPEndDisplayList(p++);
}

bool BlockRenderer::AttachInventoryAvatar(PlayState* play) {
    if(!play || !HasInventoryAvatar())return false;
    auto* __gfxCtx=play->state.gfxCtx;
    gSPDisplayList(POLY_OPA_DISP++,inventoryRoot.data());
    return true;
}

void BlockRenderer::Attach(PlayState* play) {
    GraphicsContext* gfxCtx=play->state.gfxCtx;
    ::FrameInterpolation_RecordOpenChild(__FILE__,__LINE__);GraphicsContext* __gfxCtx=gfxCtx;
#ifndef NDEBUG
    Gfx* dispRefs[4];Graph_OpenDisps(dispRefs,gfxCtx,__FILE__,__LINE__);
#endif
    Gfx_SetupDL_25Opa(gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++,frameRoot.data());
    ::FrameInterpolation_RecordCloseChild();
#ifndef NDEBUG
    Graph_CloseDisps(dispRefs,gfxCtx,__FILE__,__LINE__);
#endif
}

void BlockRenderer::Present(std::uint32_t world,Point feet,bool showAvatar,const PlayState* play) {
    Hide();
    if(textures.empty()) return;
    SnapshotEnvironment(play);
    for(auto& [key,mesh]:meshes) if(mesh.revision!=revision || mesh.world!=world) Build(mesh,world);
    for(auto* mesh:{&avatar,&scene}) {
        if(mesh->poseDirty)UpdatePose(*mesh);
        if(mesh->revision!=revision || mesh->world!=world) Build(*mesh,world);
    }
    for(auto& [key,mesh]:meshes) Relight(mesh,{0,0,0});
    Point scenePos=ToZelda(scene.origin,world);
    Relight(scene,scenePos);
    Relight(avatar,feet);
    PrepareInventoryAvatar(world);
    PruneTiles();
    // No Zelda graphics-arena allocations here: the same Zelda frame can be
    // presented many times. All transforms and the branch root have stable addresses.
    frameCommands.resize(tiles.size()+meshes.size()+16);
    Gfx* p=frameCommands.data();
    for(auto& [key,t]:tiles) if(t->dirty) { __gSPInvalidateTexCache(p++,reinterpret_cast<uintptr_t>(t->pixels.data()));t->dirty=false; }
    gDPPipeSync(p++);
    gDPSetFogColor(p++,environment.fog[0],environment.fog[1],environment.fog[2],0);
    // These are the same special cases and fixed far value used by Play_SetFog.
    int near=environment.fogNear;
    if(near>=1000) gSPFogFactor(p++,0,0);
    else if(near>=997) gSPFogFactor(p++,0x7FFF,0x8100);
    else if(near<0) gSPFogFactor(p++,0,255);
    else gSPFogPosition(p++,near,1000);
    guTranslate(&identityTransform,0,0,0);
    gSPMatrix(p++,&identityTransform,G_MTX_MODELVIEW|G_MTX_LOAD|G_MTX_NOPUSH);
    for(auto& [key,mesh]:meshes) if(!mesh.commands.empty()) __gSPDisplayList(p++,mesh.commands.data());
    if(!scene.source.empty() && ValidZeldaPosition(scenePos)) {
        Transform(sceneTransform,scenePos,1.0f/DynamicScale);
        gSPMatrix(p++,&sceneTransform,G_MTX_MODELVIEW|G_MTX_LOAD|G_MTX_NOPUSH);
        __gSPDisplayList(p++,scene.commands.data());
    }
    if(showAvatar && !avatar.source.empty() && ValidZeldaPosition(feet)) {
        Transform(avatarTransform,feet,1.0f/DynamicScale);avatarMatrix=&avatarTransform;
        gSPMatrix(p++,avatarMatrix,G_MTX_MODELVIEW|G_MTX_LOAD|G_MTX_NOPUSH);
        __gSPDisplayList(p++,avatar.commands.data());
    }
    gSPEndDisplayList(p++);frameCommands.resize(p-frameCommands.data());
    __gSPDisplayList(frameRoot.data(),frameCommands.data());
    gSPEndDisplayList(frameRoot.data()+1);
}
}
#endif
