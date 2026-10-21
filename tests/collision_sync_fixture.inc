    // Temporary private fixture: actual native geometry/actors, no shipped hooks.
    if(getenv("SOHCRAFT_TEST_LOADFILE") && InGame()) {
        auto* p=GET_PLAYER(gPlayState);
        static bool haveEntry=false;static Vec3f entry{};
        static Actor* web=nullptr;static Vec3f webStart{};
        if(!haveEntry && driving) {entry=p->actor.world.pos;haveEntry=true;}
        std::ifstream command("collision-command.txt");std::string word;
        if(command>>word) {
            command.close();std::filesystem::remove("collision-command.txt");
            if(word=="fence" || word=="entry") {
                // The fence point's floor is independently checked in the local
                // asset audit. The normal teleport/readiness handshake streams it.
                auto dest=word=="fence"?Vec3f{1630,395,1450}:entry;
                SyncPlayerAttachment(*p,{dest.x,dest.y,dest.z},yaw,EyeHeight());p->actor.velocity={0,0,0};
                ++teleport;driving=false;
            } else if(word=="web") {
                Flags_UnsetSwitch(gPlayState,60);Flags_UnsetSwitch(gPlayState,61);
                webStart={p->actor.world.pos.x,p->actor.world.pos.y,p->actor.world.pos.z+100};
                web=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_BG_YDAN_SP,
                    webStart.x,webStart.y,webStart.z,0,0,0,0x1000|(60<<6)|61);
                SPDLOG_INFO("Collision fixture original wall web spawned={}",web!=nullptr);
            } else if(word=="burn")Flags_SetSwitch(gPlayState,60);
        }
        Actor* liveWeb=nullptr;
        for(auto& list:gPlayState->actorCtx.actorLists)for(auto* a=list.head;a;a=a->next)if(a==web&&a->update)liveWeb=a;
        auto feet=Feet();
        nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},
            {"health",gSaveContext.health},{"floor",p->actor.floorHeight},{"driving",driving},
            {"nativePlayer",nativePlayer},{"scripted",Scripted()},{"world",world},{"teleport",teleport},
            {"ack",mc.teleportAck},{"flags",mc.flags},{"playerFlags",p->stateFlags1},
            {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},
            {"mcX",feet.x},{"mcY",feet.y},{"mcZ",feet.z},
            {"entryX",entry.x},{"entryY",entry.y},{"entryZ",entry.z},
            {"web",liveWeb!=nullptr},{"webId",liveWeb?actorIds[liveWeb]:0},
            {"webX",webStart.x},{"webY",webStart.y},{"webZ",webStart.z},
            {"burnSwitch",Flags_GetSwitch(gPlayState,60)!=0},{"destroySwitch",Flags_GetSwitch(gPlayState,61)!=0}};
        std::ofstream("collision-state.tmp")<<state.dump();
        MoveFileExW(L"collision-state.tmp",L"collision-state.json",MOVEFILE_REPLACE_EXISTING);
    }
