#include "CameraPolicy.h"
#include "PlayerAttachment.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
int main() {
    static CollisionHeader header{};static CamData cameras[3]{};
    header.cameraDataList=cameras;header.cameraDataListLen=3;
    cameras[0].cameraSType=CAM_SET_PREREND_FIXED;cameras[1].cameraSType=CAM_SET_PREREND_PIVOT;
    cameras[2].cameraSType=CAM_SET_NONE;
    assert(InitialImageCameraIndex(&header,1,0)==1);
    assert(InitialImageCameraIndex(&header,2,0)==0);
    assert(InitialImageCameraIndex(&header,-1,1)==1);
    assert(InitialImageCameraIndex(&header,3,0)==0);
    assert(InitialImageCameraIndex(&header,2,255)==-1);
    assert(InitialImageCameraIndex(nullptr,0,0)==-1);
    header.cameraDataList=nullptr;assert(InitialImageCameraIndex(&header,0,0)==-1);
    static PlayState play{};static Camera fixed{},normal{};static Player player{};
    assert(!UsesNativeCamera(nullptr));assert(!UsesNativeCamera(&play));
    play.cameraPtrs[MAIN_CAM]=&fixed;play.activeCamera=MAIN_CAM;
    for(auto setting:{CAM_SET_PREREND_FIXED,CAM_SET_PREREND_PIVOT,CAM_SET_PREREND_SIDE_SCROLL,
            CAM_SET_PIVOT_FROM_SIDE,CAM_SET_MARKET_BALCONY,CAM_SET_CHU_BOWLING}) {
        fixed.setting=setting;assert(UsesNativeCamera(&play));
    }
    // A normal camera in the same scene, or an active subcamera, must be respected.
    fixed.setting=CAM_SET_NORMAL0;assert(!UsesNativeCamera(&play));
    fixed.setting=CAM_SET_PREREND_FIXED;play.cameraPtrs[1]=&normal;
    normal.setting=CAM_SET_NORMAL1;play.activeCamera=1;assert(!UsesNativeCamera(&play));
    normal.setting=CAM_SET_PREREND_PIVOT;assert(UsesNativeCamera(&play));
    play.activeCamera=NUM_CAMS;assert(!UsesNativeCamera(&play));
    static MeshHeader imageRoom{};imageRoom.base.type=1;
    play.roomCtx.curRoom.meshHeader=&imageRoom;play.activeCamera=MAIN_CAM;
    fixed.setting=CAM_SET_FREE0;fixed.camDataIdx=-1;assert(NeedsImageCameraInitialization(&play));
    fixed.camDataIdx=0;assert(!NeedsImageCameraInitialization(&play));
    fixed.camDataIdx=-1;fixed.setting=CAM_SET_NORMAL0;assert(!NeedsImageCameraInitialization(&play));
    fixed.setting=CAM_SET_FREE0;imageRoom.base.type=0;assert(!NeedsImageCameraInitialization(&play));
    imageRoom.base.type=1;play.activeCamera=1;assert(!NeedsImageCameraInitialization(&play));
    // Input suspension is not camera selection: test the actual native flags
    // that Player_InBlockingCsMode combines during gameplay and entrances.
    play.activeCamera=MAIN_CAM;fixed.setting=CAM_SET_NORMAL0;
    player.stateFlags1=PLAYER_STATE1_LOADING|PLAYER_STATE1_IN_CUTSCENE;
    assert(!UsesNativePresentationCamera(&play,&player,false,false));
    player.stateFlags1=0;player.stateFlags3=PLAYER_STATE3_FLYING_WITH_HOOKSHOT;
    assert(!UsesNativePresentationCamera(&play,&player,false,true));
    for(auto flag:{PLAYER_STATE1_FREEFALL,PLAYER_STATE1_JUMPING,PLAYER_STATE1_DAMAGED,PLAYER_STATE1_CLIMBING_LEDGE}) {
        player.stateFlags1=flag;assert(!UsesNativePresentationCamera(&play,&player,false,true));
    }
    player.stateFlags1=PLAYER_STATE1_IN_CUTSCENE;
    assert(!UsesNativePresentationCamera(&play,&player,false,true));
    assert(UsesNativePresentationCamera(&play,&player,false,false));
    player.stateFlags1=0;player.csAction=1;
    assert(UsesNativePresentationCamera(&play,&player,false,true));player.csAction=0;
    play.csCtx.state=1;assert(UsesNativePresentationCamera(&play,&player,false,true));play.csCtx.state=0;
    assert(UsesNativePresentationCamera(&play,&player,true,true));
    fixed.setting=CAM_SET_PREREND_FIXED;assert(UsesNativePresentationCamera(&play,&player,false,true));
    assert(!UsesNativePresentationCamera(nullptr,&player,false,false));
    // Cosmetic replacement updates shadow/Navi anchors without changing native
    // movement, collision history, facing direction or interaction focus.
    player.actor.world.pos={100,20,80};player.actor.prevPos={98,20,78};
    player.actor.velocity={2,3,4};player.actor.speedXZ=5;player.yaw=1234;
    player.actor.shape.rot.y=2345;player.actor.world.rot.y=3456;
    player.actor.focus.pos={1,2,3};player.cylinder.dim.pos={50,60,70};
    assert(SyncPlayerBodyAnchors(player,{100,20,80},90,1.62));
    assert(player.actor.prevPos.x==98 && player.actor.world.pos.z==80);
    assert(player.actor.velocity.y==3 && player.actor.speedXZ==5);
    assert(player.yaw==1234 && player.actor.shape.rot.y==2345 && player.actor.world.rot.y==3456);
    assert(player.actor.focus.pos.x==1 && player.cylinder.dim.pos.y==60);
    assert(player.actor.shape.feetPos[FOOT_LEFT].z==75 && player.actor.shape.feetPos[FOOT_RIGHT].z==85);
    assert(player.bodyPartsPos[PLAYER_BODYPART_HAT].y>86 && player.bodyPartsPos[PLAYER_BODYPART_HAT].y<87);
    std::cout<<"PASS: fixed/pivot/side-scroll camera detection follows the active setting; cosmetic avatar anchors preserve native controls, motion and focus\n";
}
