#include <z64.h>
#include <cassert>
#include <iostream>
extern "C" BgImage* func_80096A74(PolygonType1*,PlayState*);
// Only the uninitialized-camera path should run. Touching collision data or
// choosing an image before a camera exists is the original invalid-index crash.
extern "C" bool GameInteractor_Should(int,bool,...) { assert(false);return false; }
extern "C" Vec3s* func_80041C10(CollisionContext*,s32,s32) { assert(false);return nullptr; }
extern "C" void LogUtils_HungupThread(const char*,s32) { assert(false); }
extern "C" void osSyncPrintfUnused(const char*,...) {}
int main() {
    static PlayState play{};static Camera camera{};PolygonType1 polygon{};
    play.cameraPtrs[MAIN_CAM]=&camera;play.activeCamera=MAIN_CAM;
    camera.camDataIdx=-1;assert(func_80096A74(&polygon,&play)==nullptr);
    camera.camDataIdx=-2;assert(func_80096A74(&polygon,&play)==nullptr);
    std::cout<<"PASS: image rooms wait for a valid background camera before reading collision camera data\n";
}
