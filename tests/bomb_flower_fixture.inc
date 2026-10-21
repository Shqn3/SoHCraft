    // Private native fixture only; inserted into a temporary build by its script.
    if(getenv("SOHCRAFT_TEST_LOADFILE") && InGame()) {
        static Actor* root=nullptr;
        static Actor* body=nullptr;
        static Vec3f rootStart{};
        auto* p=GET_PLAYER(gPlayState);
        std::ifstream command("flower-command.txt");std::string word;
        if(command>>word) {
            command.close();std::filesystem::remove("flower-command.txt");
            if(word=="flower") {
                root=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_BOMBF,
                    p->actor.world.pos.x+Math_SinS(p->actor.shape.rot.y)*28,p->actor.world.pos.y,
                    p->actor.world.pos.z+Math_CosS(p->actor.shape.rot.y)*28,0,0,0,BOMBFLOWER_FLOWER);
                if(root)rootStart=root->world.pos;
                SPDLOG_INFO("Bomb Flower test original root spawned={}",root!=nullptr);
            }
        }
        if(auto* held=HeldExplosive(*p))body=held;
        Actor* liveBody=nullptr;Actor* liveRoot=nullptr;
        for(auto& list:gPlayState->actorCtx.actorLists)for(auto* a=list.head;a;a=a->next) {
            if(a==body)liveBody=a;if(a==root)liveRoot=a;
        }
        nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"health",gSaveContext.health},
            {"playerY",p->actor.world.pos.y},{"floor",p->actor.floorHeight},{"driving",driving},
            {"held",HeldExplosive(*p)!=nullptr},{"heldId",p->heldActor?p->heldActor->id:-1},
            {"selected",zeldaSelected},{"nativeRight",useNativeRight},{"flags",mc.flags},
            {"right",(TestKeyState(VK_RBUTTON)&0x8000)!=0},{"eye",EyeHeight()},
            {"playerX",p->actor.world.pos.x},{"playerZ",p->actor.world.pos.z},
            {"ammo",gSaveContext.inventory.ammo[SLOT_BOMB]},{"chuAmmo",gSaveContext.inventory.ammo[SLOT_BOMBCHU]},
            {"root",liveRoot!=nullptr},{"canPick",liveRoot&&p->interactRangeActor==liveRoot},
            {"playerFlags",p->stateFlags1},{"rangeActor",p->interactRangeActor?p->interactRangeActor->id:-1},
            {"rootDistance",liveRoot?liveRoot->xzDistToPlayer:-1},{"rootHeight",liveRoot?liveRoot->yDistToPlayer:-999},
            {"rootScale",liveRoot?reinterpret_cast<EnBombf*>(liveRoot)->flowerBombScale:0},
            {"rootYaw",liveRoot?liveRoot->yawTowardsPlayer:0},{"playerYaw",p->actor.shape.rot.y},
            {"rootStable",liveRoot&&liveRoot->world.pos.x==rootStart.x&&liveRoot->world.pos.y==rootStart.y&&liveRoot->world.pos.z==rootStart.z},
            {"body",liveBody!=nullptr},{"id",liveBody?liveBody->id:-1},{"params",liveBody?liveBody->params:-99},
            {"parent",liveBody&&liveBody->parent==&p->actor},
            {"x",liveBody?liveBody->world.pos.x:0},{"y",liveBody?liveBody->world.pos.y:0},
            {"z",liveBody?liveBody->world.pos.z:0},{"speed",liveBody?liveBody->speedXZ:0},
            {"vy",liveBody?liveBody->velocity.y:0}};
        std::ofstream("flower-state.tmp")<<state.dump();
        MoveFileExW(L"flower-state.tmp",L"flower-state.json",MOVEFILE_REPLACE_EXISTING);
    }
