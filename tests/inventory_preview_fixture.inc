} // anonymous namespace
struct RendererTest {
    static nlohmann::json Portrait(BlockRenderer& r) {
        nlohmann::json s={{"vertices",r.inventoryAvatar.source.size()},{"faces",r.inventoryAvatar.faces.size()},{"textures",r.textures.size()}};
        if(!r.inventoryAvatar.drawVertices.empty())s["portraitRed"]=r.inventoryAvatar.drawVertices[0].v.cn[0];
        return s;
    }
};
namespace {
void InventoryFixtureCommands() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    std::ifstream in("inventory-preview-command.txt");std::string word;
    if(in>>word) {
        if(word=="ui") {int bits=0;in>>bits;CVarSetInteger("gMods.SoHCraft.NativeUiPressed",bits);}
        if(word=="mode") {int mode=1;in>>mode;CVarSetInteger(Enabled,mode);}
        if(word=="close")pausePending=true;
        in.close();std::filesystem::remove("inventory-preview-command.txt");
    }
}
void InventoryFixtureState() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    auto* p=GET_PLAYER(gPlayState);auto& pause=gPlayState->pauseCtx;
    auto s=RendererTest::Portrait(renderer);
    s["frame"]=gPlayState->gameplayFrames;s["scene"]=gPlayState->sceneNum;s["age"]=gSaveContext.linkAge;
    s["health"]=gSaveContext.health;s["floor"]=p->actor.floorHeight;s["y"]=p->actor.world.pos.y;
    s["pause"]=pause.state;s["page"]=pause.pageIndex;s["alpha"]=pause.alpha;
    s["hidden"]=ReplacesPlayer();s["enabled"]=CVarGetInteger(Enabled,0);s["driving"]=driving;
    s["draws"]=CVarGetInteger("SoHCraftTest.InventoryDraws",0);
    s["previewReady"]=renderer.HasInventoryAvatar();
    std::ofstream("inventory-preview-state.tmp")<<s.dump();
    MoveFileExW(L"inventory-preview-state.tmp",L"inventory-preview-state.json",MOVEFILE_REPLACE_EXISTING);
}
