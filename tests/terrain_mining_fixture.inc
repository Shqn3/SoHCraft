} // anonymous namespace
struct RendererTest {
    static unsigned Decals(BlockRenderer& r) {
        unsigned count=0;for(const auto& face:r.scene.faces)if(face.decal)++count;return count;
    }
};
namespace {
Point terrainProbe{};
bool hasTerrainProbe=false;
void TerrainFixtureCommands() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    std::ifstream in("terrain-command.txt");std::string word;
    if(in>>word) {
        if(word=="probe") {Point p;in>>p.x>>p.y>>p.z;terrainProbe=ToZelda(p,world);hasTerrainProbe=true;}
        if(word=="aim")in>>yaw>>pitch;
        in.close();std::filesystem::remove("terrain-command.txt");
    }
}
void TerrainFixtureState() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    auto* p=GET_PLAYER(gPlayState);
    nlohmann::json s={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},{"health",gSaveContext.health},
        {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},{"floor",p->actor.floorHeight},
        {"driving",driving},{"world",world},{"dugSections",terrain.SectionCount()},{"decals",RendererTest::Decals(renderer)},
        {"cutDraws",CVarGetInteger("SoHCraftTest.TerrainCuts",0)},{"teleport",teleport}};
    if(hasTerrainProbe) {
        Vec3f pos{float(terrainProbe.x),float(terrainProbe.y+160),float(terrainProbe.z)};CollisionPoly* poly=nullptr;int bgId;
        s["probeFloor"]=BgCheck_EntityRaycastFloor3(&gPlayState->colCtx,&poly,&bgId,&pos);
        s["probeDug"]=terrain.IsDug(terrainProbe);
    }
    std::ofstream("terrain-state.tmp")<<s.dump();
    MoveFileExW(L"terrain-state.tmp",L"terrain-state.json",MOVEFILE_REPLACE_EXISTING);
}
