    if(getenv("SOHCRAFT_TEST_LOADFILE") && InGame()) {
        auto* p=GET_PLAYER(gPlayState);
        std::ifstream command("boots-command.txt");std::string word;
        if(command>>word) {
            if(word=="water") {
                auto& spawn=gSaveContext.respawn[RESPAWN_MODE_DOWN];
                spawn.entranceIndex=0x10;spawn.roomIndex=0;spawn.pos={-180,100,0};spawn.yaw=0;spawn.playerParams=0xDFF;
                gSaveContext.respawnFlag=1;gPlayState->nextEntranceIndex=0x10;
                gPlayState->transitionTrigger=TRANS_TRIGGER_START;gPlayState->transitionType=TRANS_TYPE_FADE_BLACK;
            } else if(word=="equip") {
                int boots=1;if(command>>boots && boots>=1 && boots<=3) {
                    Inventory_ChangeEquipment(EQUIP_TYPE_BOOTS,boots);
                    Player_SetEquipmentData(gPlayState,p);
                }
            } else if(word=="tunic") {
                int tunic=1;if(command>>tunic && tunic>=1 && tunic<=3) {
                    Inventory_ChangeEquipment(EQUIP_TYPE_TUNIC,tunic);
                    Player_SetEquipmentData(gPlayState,p);
                }
            } else if(word=="position") {
                Point dest{};float face=0;if(command>>dest.x>>dest.y>>dest.z>>face) {
                    yaw=face;pitch=0;SyncPlayerAttachment(*p,dest,yaw,EyeHeight());
                    p->actor.velocity={0,0,0};++teleport;driving=false;
                }
            }
            command.close();std::filesystem::remove("boots-command.txt");
        }
        auto feet=Feet();
        nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},
            {"age",gSaveContext.linkAge},{"health",gSaveContext.health},{"floor",p->actor.floorHeight},
            {"driving",driving},{"scripted",Scripted()},{"hidden",ReplacesPlayer()},{"flags",mc.flags},
            {"boots",CUR_EQUIP_VALUE(EQUIP_TYPE_BOOTS)},{"nativeBoots",p->currentBoots},
            {"playerFlags",p->stateFlags1},{"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},
            {"mcX",feet.x},{"mcY",feet.y},{"mcZ",feet.z},{"fall",fallMotion.distance},{"nativeFall",p->fallDistance}};
        auto* header=gPlayState->colCtx.colHeader;bool wet=false;
        if(header)for(unsigned i=0;i<header->numWaterBoxes&&!wet;++i) {
            auto& box=header->waterBoxes[i];unsigned room=WATERBOX_ROOM(box.properties);
            if(room!=0x3F&&room!=unsigned(gPlayState->roomCtx.curRoom.num))continue;
            for(float fx:{.25f,.5f,.75f})for(float fz:{.25f,.5f,.75f})if(!wet) {
                Vec3f ray{box.xMin+box.xLength*fx,float(box.ySurface)+20,box.zMin+box.zLength*fz};
                CollisionPoly* poly=nullptr;s32 id=BG_ACTOR_MAX;
                float floor=BgCheck_EntityRaycastFloor5(gPlayState,&gPlayState->colCtx,&poly,&id,&p->actor,&ray);
                if(poly&&floor>-20000&&box.ySurface-floor>180) {
                    state["wetX"]=ray.x;state["wetZ"]=ray.z;state["wetY"]=box.ySurface-100;
                    state["wetFloor"]=floor;state["wetSurface"]=box.ySurface;wet=true;
                }
            }
        }
        std::ofstream("boots-state.tmp")<<state.dump();
        MoveFileExW(L"boots-state.tmp",L"boots-state.json",MOVEFILE_REPLACE_EXISTING);
    }
