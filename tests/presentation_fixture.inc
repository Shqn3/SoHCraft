// Private native observer/control, excluded from release builds.
struct PresentationStats {
    unsigned samples=0,cameraSamples=0,cameraErrors=0,bodyErrors=0,oldBodyOff=0,oldViewDiff=0;
    unsigned vault=0,hook=0,fall=0,text=0,cinema=0,transition=0,avatar=0;
} presentationStats;
Vec3f presentationEntry{};
bool presentationHaveEntry=false;
void PresentationProbe(bool control,bool matrixSample=false) {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    auto* p=GET_PLAYER(gPlayState);
    if(!presentationHaveEntry && driving){presentationEntry=p->actor.world.pos;presentationHaveEntry=true;}
    if(control) {
        std::ifstream input("presentation-command.txt");std::string word;
        if(input>>word) {
            if(word=="position" || word=="entry") {
                Point dest{presentationEntry.x,presentationEntry.y,presentationEntry.z};float face=-90;
                if(word=="position")input>>dest.x>>dest.y>>dest.z>>face;
                yaw=face;pitch=0;SyncPlayerAttachment(*p,dest,yaw,EyeHeight());
                p->actor.velocity={0,0,0};++teleport;driving=false;
            }else if(word=="target") {
                auto* a=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_OBJ_HSBLOCK,
                    p->actor.world.pos.x+240,p->actor.world.pos.y,p->actor.world.pos.z,0,0,0,0);
                SPDLOG_INFO("Presentation fixture original hookshot post spawned={}",a!=nullptr);
            }else if(word=="token") {
                auto* a=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_SI,
                    p->actor.world.pos.x,p->actor.world.pos.y,p->actor.world.pos.z,0,0,0,1);
                SPDLOG_INFO("Presentation fixture original Skulltula token spawned={}",a!=nullptr);
            }else if(word=="cinema")OnePointCutscene_Init(gPlayState,4220,40,&p->actor,MAIN_CAM);
            input.close();std::filesystem::remove("presentation-command.txt");
        }
    }
    bool active=MinecraftPresentation();
    bool oldBody=false;
    if(InGame() && CVarGetInteger(Enabled,0)) {
        if(Vaulting()||Riding())oldBody=Link::Get().McAlive()&&(mc.flags&proto::kMcInWorld);
        else if(!(Scripted()&&!nativePlayer))oldBody=
            (driving&&(!UsesNativeCamera(gPlayState)||renderer.HasAvatar())) ||
            (nativePlayer&&Link::Get().McAlive()&&(mc.flags&proto::kMcInWorld)&&mc.teleportAck==teleport&&
            (renderer.HasAvatar()||((ItemAiming()||EnemyMovement())&&!UsesNativeCamera(gPlayState))));
    }
    bool oldView=UsesNativeCamera(gPlayState)||(NativeSequence()&&!ItemAiming()&&!Vaulting()&&!EnemyMovement()&&!RidingView());
    if(matrixSample && active) {
        ++presentationStats.samples;
        presentationStats.oldBodyOff+=!oldBody;presentationStats.oldViewDiff+=oldView!=NativeView();
        presentationStats.bodyErrors+=!ReplacesPlayer();
        presentationStats.vault+=Vaulting();presentationStats.hook+=HookshotMovement();
        presentationStats.fall+=!Vaulting()&&!HookshotMovement()&&!(mc.flags&proto::kMcOnGround);
        presentationStats.text+=NativeText();
        presentationStats.cinema+=gPlayState->activeCamera!=MAIN_CAM&&p->csAction!=0;
        presentationStats.transition+=gPlayState->transitionTrigger!=0||(p->stateFlags1&PLAYER_STATE1_LOADING)!=0;
        presentationStats.avatar+=renderer.AvatarMatrix()!=nullptr;
        if(!NativeView() && mc.cameraMode==0) {
            ++presentationStats.cameraSamples;
            Point eye=AvatarFeet();eye.y+=EyeHeight()*proto::kUnitsPerBlock;
            auto v=gPlayState->view.eye;
            presentationStats.cameraErrors+=std::hypot(std::hypot(v.x-eye.x,v.z-eye.z),v.y-eye.y)>0.1;
        }
    }
    nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},
        {"health",gSaveContext.health},{"floor",p->actor.floorHeight},{"driving",driving},
        {"enabled",CVarGetInteger(Enabled,0)!=0},{"nativePlayer",nativePlayer},{"scripted",Scripted()},
        {"hidden",ReplacesPlayer()},{"nativeView",NativeView()},{"avatarReady",renderer.HasAvatar()},
        {"vault",Vaulting()},{"hook",HookshotMovement()},{"textActive",NativeText()},
        {"csAction",p->csAction},{"camera",gPlayState->activeCamera},{"gold",gSaveContext.inventory.gsTokens},
        {"flags",mc.flags},{"teleport",teleport},{"ack",mc.teleportAck},
        {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},
        {"samples",presentationStats.samples},{"cameraSamples",presentationStats.cameraSamples},
        {"cameraErrors",presentationStats.cameraErrors},{"bodyErrors",presentationStats.bodyErrors},
        {"oldBodyOff",presentationStats.oldBodyOff},{"oldViewDiff",presentationStats.oldViewDiff},
        {"vaultSamples",presentationStats.vault},{"hookSamples",presentationStats.hook},
        {"fallSamples",presentationStats.fall},{"textSamples",presentationStats.text},
        {"cinemaSamples",presentationStats.cinema},{"transitionSamples",presentationStats.transition},
        {"avatarSamples",presentationStats.avatar}};
    std::ofstream("presentation-state.tmp")<<state.dump();
    MoveFileExW(L"presentation-state.tmp",L"presentation-state.json",MOVEFILE_REPLACE_EXISTING);
}
