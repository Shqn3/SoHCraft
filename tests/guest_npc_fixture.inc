// Private build only: commands use the engine's own NPC, message and item handlers.
extern "C" {
void Player_StartTalking(PlayState*,Actor*);
u16 EnMd_GetText(PlayState*,Actor*);
void EnMd_BlockPath(EnMd*,PlayState*);
void EnMd_Walk(EnMd*,PlayState*);
}
bool npcAdvance=false;
EnMd* FixtureMido() {
    for(auto* a=gPlayState->actorCtx.actorLists[ACTORCAT_NPC].head;a;a=a->next)
        if(a->id==ACTOR_EN_MD&&a->update)return reinterpret_cast<EnMd*>(a);
    return nullptr;
}
void NpcFixtureCommands() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE")||!InGame())return;
    std::ifstream in("npc-command.json");if(!in)return;
    nlohmann::json c;in>>c;in.close();std::filesystem::remove("npc-command.json");
    auto op=c.value("op",std::string{});auto* m=FixtureMido();auto* p=GET_PLAYER(gPlayState);
    if(op=="advance")npcAdvance=c.value("on",true);
    if(op=="flag")Flags_SetEventChkInf(c["flag"]);
    if(op=="give")Item_Give(gPlayState,c["item"]);
    if(op=="snapshot")Anchor::Instance->SendPacket_UpdateTeamState();
    if(op=="gear") {
        Inventory_ChangeEquipment(EQUIP_TYPE_SWORD,c.value("sword",1));
        Inventory_ChangeEquipment(EQUIP_TYPE_SHIELD,c.value("shield",1));
        gSaveContext.equips.buttonItems[0]=ITEM_SWORD_KOKIRI;
        Player_SetEquipmentData(gPlayState,p);
    }
    if(op=="talk"&&m) {
        p->actor.world.pos=m->actor.world.pos;p->actor.world.pos.z+=65;
        p->actor.prevPos=p->actor.world.pos;p->actor.home.pos=p->actor.world.pos;
        ++teleport;m->actor.xzDistToPlayer=65;
        m->actor.textId=EnMd_GetText(gPlayState,&m->actor);
        p->talkActor=&m->actor;Player_StartTalking(gPlayState,&m->actor);
    }
    if(op=="race") {
        // The original network handler can change this while Mido walks.
        Anchor::Instance->OnIncomingJson({{"type","SET_FLAG"},{"clientId",1},{"sceneNum",SCENE_ID_MAX},{"flagType",FLAG_EVENT_CHECK_INF},{"flag",EVENTCHKINF_SPOKE_TO_MIDO_AFTER_DEKU_TREES_DEATH}});Anchor::Instance->ProcessIncomingPacketQueue();
    }
}
void NpcFixtureInput(Input* input) {
    if(getenv("SOHCRAFT_TEST_LOADFILE")&&npcAdvance&&InGame()&&NativeTextAcceptsInput(gPlayState->msgCtx)
       &&gPlayState->gameplayFrames%8==0)input->press.button|=BTN_A;
}
void NpcFixtureState() {
    if(!getenv("SOHCRAFT_TEST_LOADFILE")||!InGame())return;
    auto* m=FixtureMido();auto* p=GET_PLAYER(gPlayState);
    nlohmann::json s={{"frame",gPlayState->gameplayFrames},{"scene",gPlayState->sceneNum},{"health",gSaveContext.health},
        {"message",gPlayState->msgCtx.msgMode},{"length",gPlayState->msgCtx.msgLength},{"text",gPlayState->msgCtx.textId},
        {"talking",bool(p->stateFlags1&PLAYER_STATE1_TALKING)},{"driving",driving},{"nativeText",NativeText()},
        {"equipment",gSaveContext.equips.equipment},{"owned",gSaveContext.inventory.equipment},{"quest",gSaveContext.inventory.questItems},
        {"showed",bool(Flags_GetEventChkInf(EVENTCHKINF_SHOWED_MIDO_SWORD_SHIELD))},
        {"spoke",bool(Flags_GetEventChkInf(EVENTCHKINF_SPOKE_TO_MIDO_AFTER_DEKU_TREES_DEATH))},
        {"x",p->actor.world.pos.x},{"y",p->actor.world.pos.y},{"z",p->actor.world.pos.z}};
    if(m)s["mido"]={{"block",m->actionFunc==EnMd_BlockPath},{"walk",m->actionFunc==EnMd_Walk},
        {"talk",m->interactInfo.talkState},{"text",m->actor.textId},{"waypoint",m->waypoint},
        {"x",m->actor.world.pos.x},{"y",m->actor.world.pos.y},{"z",m->actor.world.pos.z}};
    std::ofstream("npc-state.tmp")<<s.dump();MoveFileExW(L"npc-state.tmp",L"npc-state.json",MOVEFILE_REPLACE_EXISTING);
}
