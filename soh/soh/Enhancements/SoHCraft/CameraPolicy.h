#pragma once
#include <z64.h>

namespace sohcraft {
inline int InitialImageCameraIndex(const CollisionHeader* header,int floorIndex,int spawnIndex) {
    if(!header || !header->cameraDataList) return -1;
    for(int index:{floorIndex,spawnIndex}) {
        if(index<0 || index>=header->cameraDataListLen) continue;
        switch(header->cameraDataList[index].cameraSType) {
            case CAM_SET_PREREND_FIXED:
            case CAM_SET_PREREND_PIVOT:
            case CAM_SET_PREREND_SIDE_SCROLL: return index;
            default: break;
        }
    }
    return -1;
}
inline bool NeedsImageCameraInitialization(const PlayState* play) {
    if(!play || play->activeCamera!=MAIN_CAM || !play->roomCtx.curRoom.meshHeader
        || play->roomCtx.curRoom.meshHeader->base.type!=1) return false;
    const auto* camera=play->cameraPtrs[MAIN_CAM];
    return camera && camera->setting==CAM_SET_FREE0 && camera->camDataIdx<0;
}
// Inspect the active camera, rather than a scene list: some rooms switch between
// a fixed view and an ordinary camera, and SoH can replace fixed camera settings.
inline bool UsesNativeCamera(const PlayState* play) {
    if(!play || play->activeCamera<0 || play->activeCamera>=NUM_CAMS) return false;
    const auto* camera=play->cameraPtrs[play->activeCamera];
    if(!camera) return false;
    switch(camera->setting) {
        case CAM_SET_PREREND_FIXED:
        case CAM_SET_PREREND_PIVOT:
        case CAM_SET_PREREND_SIDE_SCROLL:
        case CAM_SET_PIVOT_FROM_SIDE:
        case CAM_SET_MARKET_BALCONY:
        case CAM_SET_CHU_BOWLING:
            return true;
        default: return false;
    }
}

// Player_InBlockingCsMode also includes loading, hookshot pulling and spell
// input locks. Those control ownership flags do not select a cinematic view.
inline bool UsesNativePresentationCamera(const PlayState* play,const Player* player,
                                         bool text,bool gameplayMotion) {
    if(!play || !player)return false;
    if(UsesNativeCamera(play) || text || play->csCtx.state || player->csAction)return true;
    return !gameplayMotion && !(player->stateFlags1&PLAYER_STATE1_LOADING) &&
        (player->stateFlags1&(PLAYER_STATE1_DEAD|PLAYER_STATE1_IN_CUTSCENE));
}
}
