    if(getenv("SOHCRAFT_TEST_LOADFILE") && InGame()) {
        static Actor* bird=nullptr;auto* p=GET_PLAYER(gPlayState);
        std::ifstream command("cucco-command.txt");std::string word;
        if(command>>word) {
            if(word=="spawn") {
                bird=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_NIW,
                    p->actor.world.pos.x+Math_SinS(p->actor.shape.rot.y)*18,p->actor.world.pos.y,
                    p->actor.world.pos.z+Math_CosS(p->actor.shape.rot.y)*18,0,0,0,0);
            } else if(word=="position") {
                Point dest{};float face=0;if(command>>dest.x>>dest.y>>dest.z>>face) {
                    yaw=face;pitch=0;SyncPlayerAttachment(*p,dest,yaw,EyeHeight());
                    p->actor.velocity={0,0,0};++teleport;driving=false;
                }
            }
            command.close();std::filesystem::remove("cucco-command.txt");
        }
        Actor* live=nullptr;
        for(auto& list:gPlayState->actorCtx.actorLists)for(auto* a=list.head;a;a=a->next)if(a==bird)live=a;
        auto feet=Feet();
        nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},
            {"age",gSaveContext.linkAge},{"health",gSaveContext.health},{"floor",p->actor.floorHeight},
            {"driving",driving},{"scripted",Scripted()},{"hidden",ReplacesPlayer()},{"flags",mc.flags},
            {"playerFlags",p->stateFlags1},{"held",HeldCucco(*p)!=nullptr},{"heldId",p->heldActor?p->heldActor->id:-1},
            {"bird",live!=nullptr},{"parent",live&&live->parent==&p->actor},
            {"canPick",live&&p->interactRangeActor==live},{"rangeActor",p->interactRangeActor?p->interactRangeActor->id:-1},
            {"birdX",live?live->world.pos.x:0},{"birdY",live?live->world.pos.y:0},{"birdZ",live?live->world.pos.z:0},
            {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},
            {"mcX",feet.x},{"mcY",feet.y},{"mcZ",feet.z},{"fall",fallMotion.distance},{"nativeFall",p->fallDistance}};
        std::ofstream("cucco-state.tmp")<<state.dump();
        MoveFileExW(L"cucco-state.tmp",L"cucco-state.json",MOVEFILE_REPLACE_EXISTING);
    }
