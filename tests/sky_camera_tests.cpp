#include "CameraRelativeMatrices.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace sohcraft;
static MtxF Pose(Vec3f position,float scale=1) {
    MtxF m{};m.xx=m.yy=m.zz=scale;m.ww=1;m.xw=position.x;m.yw=position.y;m.zw=position.z;return m;
}
int main() {
    CameraRelativeMatrices sky;Mtx box{},sun{},moon{},world{};
    Vec3f drawnEye{100,80,-900};
    auto boxPose=Pose(drawnEye);auto sunPose=Pose({3100,1080,-400},10);
    auto moonPose=Pose({-2900,-920,-1400},25);
    sky.Record(&box,boxPose,drawnEye);sky.Record(&sun,sunPose,drawnEye);sky.Record(&moon,moonPose,drawnEye);
    // Reuse the same Zelda draw at many camera positions, including vertical
    // movement and third-person offsets. Sky vertices retain their camera-space
    // position; world objects still move relative to the eye.
    for(int i=0;i<180;i++) {
        Vec3f liveEye{100+i*1.5f,80+i*0.75f,-900-i*2.0f};
        std::unordered_map<Mtx*,MtxF> matrices{{&world,Pose({20,30,40})}};
        sky.Apply(matrices,liveEye);
        const auto& b=matrices.at(&box);const auto& s=matrices.at(&sun);const auto& m=matrices.at(&moon);
        assert(b.xw-liveEye.x==0 && b.yw-liveEye.y==0 && b.zw-liveEye.z==0);
        assert(s.xw-liveEye.x==3000 && s.yw-liveEye.y==1000 && s.zw-liveEye.z==500);
        assert(m.xw-liveEye.x==-3000 && m.yw-liveEye.y==-1000 && m.zw-liveEye.z==-500);
        assert(s.xx==10 && m.yy==25 && matrices.at(&world).xw==20);
    }
    // Preserve interpolated sky rotation/scaling and deliberate quake offsets.
    auto interpolated=Pose({-100,-200,-300},2);interpolated.xy=0.4f;interpolated.yx=-0.4f;
    sky.Record(&box,Pose({102,83,-904}),drawnEye);
    std::unordered_map<Mtx*,MtxF> matrices{{&box,interpolated}};
    sky.Apply(matrices,{600,400,200});const auto& b=matrices.at(&box);
    assert(b.xw==602 && b.yw==403 && b.zw==196 && b.xy==0.4f && b.yx==-0.4f && b.zz==2);
    // A second record after SkyboxDraw_UpdateMatrix supersedes the earlier pose.
    sky.Record(&box,Pose({200,300,400}),{200,300,400});sky.Apply(matrices,{500,600,700});
    assert(matrices.at(&box).xw==500 && matrices.at(&box).yw==600);
    sky.Clear();matrices.clear();sky.Apply(matrices,{0,0,0});assert(matrices.empty());
    sky.Record(nullptr,boxPose,drawnEye);sky.Apply(matrices,drawnEye);assert(matrices.empty());
    auto nan=std::numeric_limits<float>::quiet_NaN();sky.Record(&box,Pose({nan,0,0}),drawnEye);
    sky.Apply(matrices,drawnEye);assert(matrices.empty());
    sky.Record(&box,boxPose,drawnEye);sky.Apply(matrices,{0,nan,0});assert(matrices.empty());
    std::cout<<"PASS: skybox/sun/moon stay camera-centered across display frames; sky rotation/scale and quake offsets survive, world matrices remain untouched, stale/invalid records are excluded\n";
}
