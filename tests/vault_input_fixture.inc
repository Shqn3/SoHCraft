    // Private observer after the complete native player/attachment update.
    if(getenv("SOHCRAFT_TEST_LOADFILE") && InGame()) {
        auto* p=GET_PLAYER(gPlayState);
        std::ifstream command("vault-command.txt");std::string word;
        if(command>>word) {
            if(word=="position") {
                Point dest{};float face=0;
                if(command>>dest.x>>dest.y>>dest.z>>face) {
                    yaw=face;pitch=0;SyncPlayerAttachment(*p,dest,yaw,EyeHeight());
                    p->actor.velocity={0,0,0};++teleport;driving=false;
                }
            }
            command.close();std::filesystem::remove("vault-command.txt");
        }
        auto oldLanding=[&]() {
            Point end{};double radius=VaultRadius();
            if(!VaultDestination(*p,Feet(),radius,end))return false;
            // Exact 0.2.37 footprint requirement, retained only for diagnosis.
            for(int i=0;i<9;++i) {
                double a=(i-1)*3.141592653589793/4;
                Vec3f sample{float(end.x+(i?std::cos(a)*radius:0)),float(end.y+2),float(end.z+(i?std::sin(a)*radius:0))};
                CollisionPoly* poly=nullptr;
                float y=BgCheck_EntityRaycastFloor1(&gPlayState->colCtx,&poly,&sample);
                if(!poly || poly->normal.y<28000 || std::abs(y-end.y)>2.5)return false;
            }
            return VaultBodyClear(end,VaultHeight(),radius);
        };
        bool nativeEligible=VaultEligible(*p,mc.flags&proto::kMcOnGround,mc.flags&proto::kMcSneaking,
            mc.flags&proto::kMcSwimming,mc.flags&proto::kMcFlying,mc.flags&proto::kMcBlocking,yaw);
        bool landing=false;
        for(double inset:{VaultRadius()+4,5.,10.}) {
            Point end{};
            landing|=VaultDestination(*p,Feet(),VaultRadius(),end,inset)&&VaultLandingClear(end,VaultHeight(),VaultRadius());
        }
        auto feet=Feet();
        nlohmann::json state={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},
            {"health",gSaveContext.health},{"floor",p->actor.floorHeight},{"driving",driving},
            {"nativePlayer",nativePlayer},{"scripted",Scripted()},{"flags",mc.flags},
            {"vault",Vaulting()},{"hidden",ReplacesPlayer()},{"ledge",p->ledgeClimbType},
            {"rise",p->yDistToLedge},{"reach",p->ageProperties->unk_0C},{"wallDistance",p->distToInteractWall},
            {"wall",p->actor.wallPoly!=nullptr},{"nativeEligible",nativeEligible},{"oldLanding",oldLanding()},
            {"landing",landing},{"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},
            {"mcX",feet.x},{"mcY",feet.y},{"mcZ",feet.z},{"endX",vault.end.x},{"endY",vault.end.y},{"endZ",vault.end.z}};
        std::ofstream("vault-state.tmp")<<state.dump();
        MoveFileExW(L"vault-state.tmp",L"vault-state.json",MOVEFILE_REPLACE_EXISTING);
    }
