#include "BlockRenderer.h"
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
extern "C" {
void gSPVertex(Gfx* g,uintptr_t v,int n,int start) { __gSPVertex(g,v,n,start); }
void gSPDisplayList(Gfx*,Gfx*) {}
void FrameInterpolation_RecordOpenChild(const void*,int) {}
void FrameInterpolation_RecordCloseChild() {}
void Graph_OpenDisps(Gfx**,GraphicsContext*,const char*,s32) {}
void Graph_CloseDisps(Gfx**,GraphicsContext*,const char*,s32) {}
void Gfx_SetupDL_25Opa(GraphicsContext*) {}
void guTranslate(Mtx*,f32,f32,f32) {}
Mtx* Matrix_MtxFToMtx(MtxF* src,Mtx* dest) { std::memcpy(dest,src,sizeof(MtxF));return dest; }
}
namespace sohcraft {
struct RendererTest {
    static int Run(const char* path) {
        BlockRenderer renderer;std::ifstream stream(path,std::ios::binary);
        std::vector<std::uint8_t> avatar,scene;
        unsigned type=0,bytes=0;
        while(stream.read(reinterpret_cast<char*>(&type),4) && stream.read(reinterpret_cast<char*>(&bytes),4)) {
            if(bytes>64u<<20)return 2;std::vector<std::uint8_t> packet(bytes);
            if(!stream.read(reinterpret_cast<char*>(packet.data()),bytes))return 3;
            if(type==proto::kRenAvatar)avatar=packet;
            else if(type==proto::kRenScene)scene=packet;
            else renderer.Message(type,packet.data(),bytes);
        }
        if(avatar.empty() || scene.empty())return 4;
        renderer.Message(proto::kRenAvatar,avatar.data(),avatar.size());renderer.Message(proto::kRenScene,scene.data(),scene.size());
        renderer.Present(0,{0,0,0},true);
        unsigned faces=0,loads=0,vertices=0,commands=0;
        for(auto* mesh:{&renderer.avatar,&renderer.scene}) {
            faces+=mesh->faces.size();commands+=mesh->commands.size();
            for(auto command:mesh->commands) {loads+=(command.words.w0>>24)==G_LOADBLOCK;vertices+=(command.words.w0>>24)==G_VTX;}
        }
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<1000;++i) {
            for(auto [message,packet,header]:{std::tuple{proto::kRenAvatar,&avatar,8u},std::tuple{proto::kRenScene,&scene,32u}}) {
                unsigned batches;std::memcpy(&batches,packet->data()+header-8,4);
                auto* vertex=reinterpret_cast<proto::RenVertex*>(packet->data()+header+batches*16);
                vertex[0].x+=0.0002f;
                renderer.Message(message,packet->data(),packet->size());
            }
            renderer.Present(0,{0,0,0},true);
        }
        double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/1000;
        std::cout<<"triangles="<<faces<<" texture_loads="<<loads<<" vertex_loads="<<vertices<<" commands="<<commands<<" mean_pose_cpu_us="<<us<<"\n";
        return 0;
    }
};
}
int main(int argc,char** argv) {return argc==2 ? sohcraft::RendererTest::Run(argv[1]) : 1;}
