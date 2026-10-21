void EffectsCommands() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    auto* p=GET_PLAYER(gPlayState);
    std::ifstream in("effects-command.json");if(!in)return;
    nlohmann::json c;try{in>>c;}catch(...){return;}in.close();std::filesystem::remove("effects-command.json");
    auto op=c.value("op",std::string());
    if(op=="pose") {
        SyncPlayerAttachment(*p,{c["x"],c["y"],c["z"]},yaw,EyeHeight());p->actor.velocity={0,0,0};
        Player_SetupAction(gPlayState,p,Player_Action_Idle,0);p->stateFlags1=0;p->stateFlags2=0;
        ++teleport;driving=false;fallMotion.Reset();
    } else if(op=="aim") {yaw=c["yaw"];pitch=c["pitch"];}
    else if(op=="health"){gSaveContext.health=160;gSaveContext.healthCapacity=160;p->invincibilityTimer=0;}
    else if(op=="gear") {
        INV_CONTENT(ITEM_STICK)=ITEM_STICK;AMMO(ITEM_STICK)=30;
        gSaveContext.inventory.equipment|=1;gSaveContext.equips.buttonItems[0]=ITEM_SWORD_KOKIRI;
        gSaveContext.equips.buttonItems[1]=ITEM_STICK;gSaveContext.equips.cButtonSlots[0]=SLOT_STICK;
        gSaveContext.isMagicAcquired=1;gSaveContext.magicLevel=1;gSaveContext.magic=48;gSaveContext.magicCapacity=48;Magic_Reset(gPlayState);
    } else if(op=="light"){p->unk_860=200;}
    else if(op=="web") {
        Flags_UnsetSwitch(gPlayState,60);Flags_UnsetSwitch(gPlayState,61);
        Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_BG_YDAN_SP,c["x"],c["y"],c["z"],0,c.value("rot",0),0,(c.value("wall",false)?0x1000:0)|(60<<6)|61);
    } else if(op=="clearweb") {
        for(auto* a=gPlayState->actorCtx.actorLists[ACTORCAT_BG].head;a;a=a->next)
            if(a->id==ACTOR_BG_YDAN_SP && static_cast<BgYdanSp*>(static_cast<void*>(a))->isDestroyedSwitchFlag==61)Actor_Kill(a);
    }
}
void EffectsState() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE") || !InGame())return;
    auto* p=GET_PLAYER(gPlayState);auto webs=nlohmann::json::array();
    for(auto* a=gPlayState->actorCtx.actorLists[ACTORCAT_BG].head;a;a=a->next)if(a->id==ACTOR_BG_YDAN_SP && a->update) {
        auto* w=reinterpret_cast<BgYdanSp*>(a);
        webs.push_back({{"x",a->world.pos.x},{"y",a->world.pos.y},{"z",a->world.pos.z},{"kind",a->params},
            {"bg",w->dyna.bgId},{"timer",w->timer},{"switch",w->isDestroyedSwitchFlag},{"amplitude",w->unk_16C}});
    }
    auto water=nlohmann::json::array();auto* col=gPlayState->colCtx.colHeader;
    for(int i=0;col && i<col->numWaterBoxes;++i){auto b=col->waterBoxes[i];water.push_back({b.xMin,b.ySurface,b.zMin,b.xLength,b.zLength,b.properties});}
    auto effects=nlohmann::json::array();
    for(auto* a=gPlayState->actorCtx.actorLists[ACTORCAT_ITEMACTION].head;a;a=a->next)if(a->id==ACTOR_EN_M_THUNDER && a->update) {
        auto* e=reinterpret_cast<EnMThunder*>(a);effects.push_back({{"radius",e->collider.dim.radius},{"damage",e->collider.info.toucher.dmgFlags},
            {"alpha",e->unk_1AC},{"light",e->lightInfo.params.point.radius},{"mode",e->unk_1C6},{"glow",e->unk_1C8}});
    }
    auto tip=p->meleeWeaponInfo[0].tip;
    nlohmann::json s={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},{"room",gPlayState->roomCtx.curRoom.num},
        {"health",gSaveContext.health},{"magic",gSaveContext.magic},{"magicState",gSaveContext.magicState},
        {"driving",driving},{"scripted",Scripted()},{"world",world},{"teleport",teleport},{"ack",mc.teleportAck},
        {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z},{"floor",p->actor.floorHeight},
        {"floorBg",p->actor.floorBgId},{"fall",p->fallDistance},{"fallPeak",fallMotion.peak},{"flags",mc.flags},
        {"water",NativeWaterContact(Feet())},{"soft",SoftLanding(p)},{"stick",p->heldItemAction},{"burn",p->unk_860},
        {"tip",{tip.x,tip.y,tip.z}},{"webs",webs},{"waterBoxes",water},{"effects",effects},{"selected",zeldaSelected},
        {"charge",spinHeld},{"destroy",Flags_GetSwitch(gPlayState,61)!=0}};
    std::ofstream("effects-state.tmp")<<s.dump();MoveFileExW(L"effects-state.tmp",L"effects-state.json",MOVEFILE_REPLACE_EXISTING);
}
