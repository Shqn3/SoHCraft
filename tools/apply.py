"""Apply the SoHCraft adapter to an unmodified Shipwright 9.2.3 checkout."""
from pathlib import Path
import argparse, subprocess, shutil

parser = argparse.ArgumentParser()
parser.add_argument('checkout', type=Path)
args = parser.parse_args()
checkout = args.checkout.resolve()
source = Path(__file__).resolve().parent.parent
expected = 'cb71e22a79bc5d1f688fa881795bbd93094895fc'
head = subprocess.check_output(['git', '-C', str(checkout), 'rev-parse', 'HEAD'], text=True).strip()
if head != expected:
    raise SystemExit('This adapter requires the exact Shipwright 9.2.3 commit ' + expected)

def change(relative, before, after):
    path = checkout / relative
    text = path.read_text(encoding='utf-8')
    if after in text:
        return
    if text.count(before) != 1:
        raise SystemExit('Could not find the expected 9.2.3 insertion point in ' + relative)
    path.write_text(text.replace(before, after), encoding='utf-8')

change('soh/soh/OTRGlobals.cpp', 'void RunCommands(Gfx* Commands,', '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid RunCommands(Gfx* Commands,')
if '        SoHCraft_Present();' not in (checkout/'soh/soh/OTRGlobals.cpp').read_text(encoding='utf-8'):
    change('soh/soh/OTRGlobals.cpp', '        wnd->DrawAndRunGraphicsCommands(Commands, m);', '        SoHCraft_Present();\n        wnd->DrawAndRunGraphicsCommands(Commands, m);')
# Upgrade already-applied adapters as well as clean 9.2.3 checkouts.
for relative, old, new in [
    ('soh/src/overlays/actors/ovl_player_actor/z_player.c', '    if (SoHCraft_IsDriving()) return;', '    if (SoHCraft_ReplacesPlayer()) return;'),
    ('soh/src/overlays/actors/ovl_player_actor/z_player.c', '    if (SoHCraft_ReplacesPlayer()) return;', '    if (SoHCraft_ReplacesPlayer()) {\n        SoHCraft_DrawPlayerItems(play2, thisx);\n        return;\n    }'),
    ('soh/src/code/z_play.c', '        if (!SoHCraft_IsDriving()) Interface_Draw(play);', '        Interface_Draw(play); // SoHCraft retains the Zelda HUD alongside Minecraft.'),
    ('soh/src/code/z_play.c', '        if (!SoHCraft_UsesMinecraftHud()) Interface_Draw(play);', '        Interface_Draw(play); // SoHCraft retains the Zelda HUD alongside Minecraft.'),
]:
    path = checkout / relative
    text = path.read_text(encoding='utf-8')
    if old in text:
        path.write_text(text.replace(old, new), encoding='utf-8')
if 'sohcraftSavedOpa' not in (checkout/'soh/src/overlays/actors/ovl_player_actor/z_player.c').read_text(encoding='utf-8'):
    change('soh/src/overlays/actors/ovl_player_actor/z_player.c', 'void Player_Draw(Actor* thisx, PlayState* play2) {', '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid Player_Draw(Actor* thisx, PlayState* play2) {\n    if (SoHCraft_ReplacesPlayer()) {\n        SoHCraft_DrawPlayerItems(play2, thisx);\n        return;\n    }')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c', 'void Player_Update(Actor* thisx, PlayState* play) {',
       '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid Player_Update(Actor* thisx, PlayState* play) {\n    SoHCraft_BeforePlayerUpdate();')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c', '        Player_UpdateCommon(this, play, &sp44);',
       '        SoHCraft_ApplyPlayerInput(&sp44);\n        Player_UpdateCommon(this, play, &sp44);')
# Minecraft owns jumping, ladders and edge movement; the hidden native actor
# must not enter a second ledge animation or restore its previous position.
change('libultraship/src/fast/Fast3dWindow.cpp', 'bool Fast3dWindow::KeyDown(int32_t scancode) {',
       'bool Fast3dWindow::KeyDown(int32_t scancode) {\n'
       '    if (scancode == static_cast<int32_t>(Ship::KbScancode::LUS_KB_SPACE) &&\n'
       '        Ship::Context::GetInstance()->GetConsoleVariables()->GetInteger("gMods.SoHCraft.InputCaptured", 0))\n'
       '        Ship::Context::GetInstance()->GetConsoleVariables()->SetInteger("gMods.SoHCraft.VaultPressed", 1);')
for entry in ['s32 Player_ActionHandler_12(Player* this, PlayState* play) {',
              's32 func_8083A6AC(Player* this, PlayState* play) {']:
    change('soh/src/overlays/actors/ovl_player_actor/z_player.c', entry,
           entry+'\n    if (SoHCraft_IsDriving()) return 0;')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '    this->fallDistance = this->fallStartHeight - (s32)this->actor.world.pos.y;',
       '    this->fallDistance = this->fallStartHeight - (s32)this->actor.world.pos.y;\n    if (SoHCraft_IsDriving()) {\n        func_80838FB8(play, this);\n        return;\n    }')
# Steve's contact radius must reach Zelda's contextual grab/enter walls.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '    Actor_UpdateBgCheckInfo(play, &this->actor, vWallCheckHeight, vWallCheckRadius, ceilingCheckHeight, flags);',
       '    vWallCheckRadius = SoHCraft_PlayerWallRadius(vWallCheckRadius);\n    Actor_UpdateBgCheckInfo(play, &this->actor, vWallCheckHeight, vWallCheckRadius, ceilingCheckHeight, flags);')
# Minecraft's replacement body can crawl at either native age. Native/randomizer
# eligibility checks inside this branch are preserved.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '    if (!LINK_IS_ADULT && !(this->stateFlags1 & PLAYER_STATE1_IN_WATER) && (interactWallFlags & 0x30)) {',
       '    if ((!LINK_IS_ADULT || SoHCraft_IsDriving()) && !(this->stateFlags1 & PLAYER_STATE1_IN_WATER) && (interactWallFlags & 0x30)) {')
# Native floor effects and dynamic actors must observe Minecraft's support.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c', '#include "global.h"',
       '#include "global.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '    Actor_UpdateBgCheckInfo(play, &this->actor, vWallCheckHeight, vWallCheckRadius, ceilingCheckHeight, flags);',
       '    Actor_UpdateBgCheckInfo(play, &this->actor, vWallCheckHeight, vWallCheckRadius, ceilingCheckHeight, flags);\n    SoHCraft_SyncFloorContact(play, this);')
change('soh/src/code/z_play.c', '        Interface_Draw(play);', '        Interface_Draw(play); // SoHCraft retains the Zelda HUD alongside Minecraft.')
change('soh/src/code/z_play.c', '        Interface_Draw(play); // SoHCraft retains the Zelda HUD alongside Minecraft.',
       '        SoHCraft_DrawMinecraftOverlay(play);\n        Interface_Draw(play); // SoHCraft retains the Zelda HUD alongside Minecraft.')
change('soh/src/code/z_play.c', 'void Play_DrawOverlayElements(PlayState* play) {', '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid Play_DrawOverlayElements(PlayState* play) {')
change('soh/src/code/z_play.c', 'void Play_Update(PlayState* play) {', '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid Play_Update(PlayState* play) {')
change('soh/src/code/z_play.c', '    Input* input = play->state.input;',
       '    SoHCraft_ApplyDialogueInput(play);\n    Input* input = play->state.input;')

# Native nuts/rocks reject a child's Hylian shield even after a valid bounce.
# A Minecraft shield supplies a live reflection matrix and can reflect at either age.
for relative, header, before, after in [
    ('soh/src/overlays/actors/ovl_En_Nutsball/z_en_nutsball.c', 'z_en_nutsball.h',
     '((player->currentShield == PLAYER_SHIELD_HYLIAN) && LINK_IS_ADULT))',
     '((player->currentShield == PLAYER_SHIELD_HYLIAN) && (LINK_IS_ADULT || SoHCraft_HasReflectingShield())))'),
    ('soh/src/overlays/actors/ovl_En_Okuta/z_en_okuta.c', 'z_en_okuta.h',
     '(player->currentShield == PLAYER_SHIELD_HYLIAN && LINK_IS_ADULT))',
     '(player->currentShield == PLAYER_SHIELD_HYLIAN && (LINK_IS_ADULT || SoHCraft_HasReflectingShield())))'),
]:
    change(relative, '#include "' + header + '"', '#include "' + header + '"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
    change(relative, before, after)

# A debug warp / newly initialized image room can draw before Camera_Update has
# selected its background. A negative index must not read before cameraDataList.
change('soh/src/code/z_room.c', '    camId = camera->camDataIdx;',
       '    camId = camera->camDataIdx;\n    if (camId < 0) return NULL;')
change('soh/src/code/z_room.c', '    sp94 = (flags & 1) && sp98 && bgImage->source && !(SREG(25) & 1);',
       '    sp94 = (flags & 1) && sp98 && bgImage && bgImage->source && !(SREG(25) & 1);')

# Recenter sky geometry against the live Minecraft eye on each display present.
# Record only matrices created by the current draw; never retain arena pointers
# across native draws or scene teardown. Sun/moon use the same camera-relative path.
change('soh/src/code/z_vr_box_draw.c', '#include "soh/frame_interpolation.h"',
       '#include "soh/frame_interpolation.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/code/z_vr_box_draw.c', '    return MATRIX_TOMTX(sSkyboxDrawMatrix);',
       '    Mtx* matrix = MATRIX_TOMTX(sSkyboxDrawMatrix);\n    SoHCraft_RecordSkyMatrix(matrix);\n    return matrix;')
change('soh/src/code/z_vr_box_draw.c', '    MATRIX_TOMTX(sSkyboxDrawMatrix);',
       '    MATRIX_TOMTX(sSkyboxDrawMatrix);\n    SoHCraft_RecordSkyMatrix(sSkyboxDrawMatrix);')
change('soh/src/code/z_kankyo.c', 'void Environment_DrawSunAndMoon(PlayState* play) {',
       '#include "soh/Enhancements/SoHCraft/SoHCraft.h"\n\nvoid Environment_DrawSunAndMoon(PlayState* play) {')
change('soh/src/code/z_kankyo.c',
       '        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);\n        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_LOAD);\n        Gfx_SetupDL_54Opa(play->state.gfxCtx);',
       '        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);\n        Mtx* sohcraftSunMatrix = MATRIX_NEWMTX(play->state.gfxCtx);\n        SoHCraft_RecordSkyMatrix(sohcraftSunMatrix);\n        gSPMatrix(POLY_OPA_DISP++, sohcraftSunMatrix, G_MTX_LOAD);\n        Gfx_SetupDL_54Opa(play->state.gfxCtx);')
change('soh/src/code/z_kankyo.c',
       '        if (alpha > 0.0f) {\n            gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_LOAD);\n            Gfx_SetupDL_51Opa(play->state.gfxCtx);',
       '        if (alpha > 0.0f) {\n            Mtx* sohcraftMoonMatrix = MATRIX_NEWMTX(play->state.gfxCtx);\n            SoHCraft_RecordSkyMatrix(sohcraftMoonMatrix);\n            gSPMatrix(POLY_OPA_DISP++, sohcraftMoonMatrix, G_MTX_LOAD);\n            Gfx_SetupDL_51Opa(play->state.gfxCtx);')

change('soh/src/code/z_actor.c', '#include "global.h"',
       '#include "global.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/code/z_actor.c', '        if (i == ACTORCAT_BG) {\n            DynaPoly_Setup(play, &play->colCtx.dyna);',
       '        if (i == ACTORCAT_BG) {\n            SoHCraft_UpdateBlockCollision(play);\n            DynaPoly_Setup(play, &play->colCtx.dyna);')
# Reserve a bounded budget for Minecraft terrain without reducing Zelda's own
# capacity. Vertex indices remain within the native 13-bit polygon format.
change('soh/src/code/z_bgcheck.c', '    colCtx->dyna.vtxListMax *= 2;',
       '    colCtx->dyna.vtxListMax *= 2;\n    colCtx->memSize += 8192 * sizeof(CollisionPoly) + 4096 * sizeof(Vec3s) + 8192 * sizeof(SSNode);\n    colCtx->dyna.polyListMax += 8192;\n    colCtx->dyna.vtxListMax += 4096;\n    colCtx->dyna.polyNodesMax += 8192;')
# F1 belongs to Minecraft during capture; Escape always opens the SoH menu.
change('libultraship/src/ship/window/gui/Gui.cpp',
       '    if (ImGui::IsKeyPressed(TOGGLE_BTN, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||',
       '    if ((ImGui::IsKeyPressed(TOGGLE_BTN, false) &&\n         !Ship::Context::GetInstance()->GetConsoleVariables()->GetInteger("gMods.SoHCraft.InputCaptured", 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||')
change('libultraship/src/fast/Fast3dWindow.cpp',
       '    if (scancode == Ship::Context::GetInstance()->GetWindow()->GetMouseCaptureScancode()) {',
       '    if (scancode == Ship::Context::GetInstance()->GetWindow()->GetMouseCaptureScancode() &&\n        !Ship::Context::GetInstance()->GetConsoleVariables()->GetInteger("gMods.SoHCraft.InputCaptured", 0)) {')
gui = 'libultraship/src/ship/window/gui/Gui.cpp'
# Escape always belongs to SoH. F10 toggles Minecraft screens.
path = checkout / gui
text = path.read_text(encoding='utf-8')
original = text
marker = 'gMods.SoHCraft.InputCaptured'
escape = 'ImGui::IsKeyPressed(ImGuiKey_Escape, false)'
getter = 'Ship::Context::GetInstance()->GetConsoleVariables()->GetInteger("' + marker + '", 0)'
text = text.replace('(' + escape + ' && !' + getter + ')', escape)
before = 'ImGui::IsKeyPressed(ImGuiKey_R, false)) {'
after = 'ImGui::IsKeyPressed(ImGuiKey_R, false) && !' + getter + ') {'
if after not in text:
    text = text.replace(before, after)
if text != original:
    path.write_text(text, encoding='utf-8')
change('soh/src/code/z_play.c', '                    CollisionCheck_Damage(play, &play->colChkCtx);',
       '                    SoHCraft_CombatBeforeDamage();\n                    CollisionCheck_Damage(play, &play->colChkCtx);\n                    SoHCraft_CombatAfterDamage();')
change('soh/soh/OTRGlobals.cpp', '        wnd->DrawAndRunGraphicsCommands(Commands, m);',
       '        auto craftMatrices = m;\n        SoHCraft_AdjustMatrices(craftMatrices);\n        wnd->DrawAndRunGraphicsCommands(Commands, craftMatrices);')
# Evaluate the native skeleton for weapon colliders and muzzle/hand matrices even
# while Steve replaces Link. Discard only the body display lists before get-item drawing.
change('soh/src/code/code_800EC960.c','#include "global.h"','#include "global.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/code/code_800EC960.c','    sCurOcarinaBtnPress = input->cur.button;',
       '    SoHCraft_ApplyOcarinaInput(input);\n    sCurOcarinaBtnPress = input->cur.button;')
player_path=checkout/'soh/src/overlays/actors/ovl_player_actor/z_player.c'
player_text=player_path.read_text(encoding='utf-8')
if 'sohcraftSavedOpa' not in player_text:
    start=player_text.index('void Player_Draw(Actor* thisx, PlayState* play2) {')
    end=player_text.index('\nvoid Player_Destroy(',start)
    part=player_text[start:end]
    part=part.replace('    if (SoHCraft_ReplacesPlayer()) {\n        SoHCraft_DrawPlayerItems(play2, thisx);\n        return;\n    }\n','')
    part=part.replace('    OPEN_DISPS(play->state.gfxCtx);',
        '    OPEN_DISPS(play->state.gfxCtx);\n    Gfx* sohcraftSavedOpa = POLY_OPA_DISP;\n    Gfx* sohcraftSavedXlu = POLY_XLU_DISP;')
    part=part.replace('        if (this->unk_862 > 0) {',
        '        if (SoHCraft_ReplacesPlayer()) {\n            POLY_OPA_DISP = sohcraftSavedOpa;\n            POLY_XLU_DISP = sohcraftSavedXlu;\n        }\n        if (this->unk_862 > 0) {')
    player_text=player_text[:start]+part+player_text[end:]
    player_path.write_text(player_text,encoding='utf-8')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            POLY_XLU_DISP = sohcraftSavedXlu;',
       '            POLY_XLU_DISP = sohcraftSavedXlu;\n            SoHCraft_SyncHeldStick(play, this);')
change('soh/src/code/z_play.c', '                    CollisionCheck_AT(play, &play->colChkCtx);',
       '                    SoHCraft_BeforeCollision();\n                    CollisionCheck_AT(play, &play->colChkCtx);')
change('soh/src/code/z_player_lib.c', '#include "global.h"',
       '#include "global.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/code/z_player_lib.c',
       '    Player_DrawImpl(play, skelAnime->skeleton, skelAnime->jointTable, skelAnime->dListCount, 0, tunic, boots, 0,\n                    Player_OverrideLimbDrawPause, NULL, &playerSwordAndShield);',
       '    int craftInventoryPlayer = SoHCraft_DrawInventoryPlayer(play);\n    if (!craftInventoryPlayer) {\n        Player_DrawImpl(play, skelAnime->skeleton, skelAnime->jointTable, skelAnime->dListCount, 0, tunic, boots, 0,\n                        Player_OverrideLimbDrawPause, NULL, &playerSwordAndShield);\n    }')
# Restrict the optional Link-specific Triforce decoration to the native preview.
path=checkout/'soh/src/code/z_player_lib.c'
text=path.read_text(encoding='utf-8');start=text.index('void Player_DrawPauseImpl(');end=text.index('\nvoid Player_DrawPause(',start)
part=text[start:end].replace('    if (CVarGetInteger(CVAR_GENERAL("PauseMenuAnimatedLinkTriforce"), 0)) {','    if (!craftInventoryPlayer && CVarGetInteger(CVAR_GENERAL("PauseMenuAnimatedLinkTriforce"), 0)) {')
path.write_text(text[:start]+part+text[end:],encoding='utf-8')
path=checkout/'soh/src/code/z_player_lib.c'
text=path.read_text(encoding='utf-8')
start=text.index('void Player_UpdateShieldCollider(')
end=text.index('\nVec3f D_80126080',start)
part=text[start:end]
if 'SoHCraft_OwnsShield' not in part:
    part=part.replace('    if (this->stateFlags1 & PLAYER_STATE1_SHIELDING) {',
                      '    if (SoHCraft_OwnsShield()) return;\n    if (this->stateFlags1 & PLAYER_STATE1_SHIELDING) {')
    path.write_text(text[:start]+part+text[end:],encoding='utf-8')
change('soh/src/code/z_collision_check.c', '#include "global.h"',
       '#include "global.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
path=checkout/'soh/src/code/z_collision_check.c'
text=path.read_text(encoding='utf-8')
start=text.index('void CollisionCheck_AC(PlayState*')
end=text.index('\n/**',start)
part=text[start:end]
if 'SoHCraft_ShieldAllowsAttack' not in part:
    part=part.replace('        if (colAC != NULL && colAC->acFlags & AC_ON) {',
                      '        if (colAC != NULL && colAC->acFlags & AC_ON) {\n            if (!SoHCraft_ShieldAllowsAttack(colAT, colAC)) continue;')
    path.write_text(text[:start]+part+text[end:],encoding='utf-8')
path=checkout/'libultraship/src/fast/Fast3dWindow.cpp'
text=path.read_text(encoding='utf-8')
start=text.index('bool Fast3dWindow::KeyDown(int32_t scancode) {')
end=text.index('\nvoid Fast3dWindow::AllKeysUp()',start)
part=text[start:end]
if 'gMods.SoHCraft.NativeUiPressed' not in part:
    part=part.replace('    bool isProcessed =', '    auto craftVars=Ship::Context::GetInstance()->GetConsoleVariables();\n    unsigned craftPress=0;\n    if(craftVars->GetInteger("gMods.SoHCraft.Enabled",0)) {\n        if(scancode==static_cast<int32_t>(Ship::KbScancode::LUS_KB_J))craftPress=128;\n        if(craftVars->GetInteger("gMods.SoHCraft.NativeUiActive",0)) {\n            switch(static_cast<Ship::KbScancode>(scancode)) {\n                case Ship::KbScancode::LUS_KB_D: case Ship::KbScancode::LUS_KB_ARROWKEY_RIGHT: craftPress=1;break;\n                case Ship::KbScancode::LUS_KB_A: case Ship::KbScancode::LUS_KB_ARROWKEY_LEFT: craftPress=2;break;\n                case Ship::KbScancode::LUS_KB_W: case Ship::KbScancode::LUS_KB_ARROWKEY_UP: craftPress=4;break;\n                case Ship::KbScancode::LUS_KB_S: case Ship::KbScancode::LUS_KB_ARROWKEY_DOWN: craftPress=8;break;\n                case Ship::KbScancode::LUS_KB_ENTER: craftPress=16;break;\n                case Ship::KbScancode::LUS_KB_G: craftPress=32;break;\n                case Ship::KbScancode::LUS_KB_SPACE: craftPress=64;break;\n                case Ship::KbScancode::LUS_KB_1: craftPress=256;break;\n                case Ship::KbScancode::LUS_KB_2: craftPress=512;break;\n                case Ship::KbScancode::LUS_KB_3: craftPress=1024;break;\n                case Ship::KbScancode::LUS_KB_Q: craftPress=2048;break;\n                case Ship::KbScancode::LUS_KB_E: craftPress=4096;break;\n                default:break;\n            }\n        }\n        if(craftPress)craftVars->SetInteger("gMods.SoHCraft.NativeUiPressed",craftVars->GetInteger("gMods.SoHCraft.NativeUiPressed",0)|craftPress);\n    }\n' + '    bool isProcessed =',1)
    path.write_text(text[:start]+part+text[end:],encoding='utf-8')
change('libultraship/src/fast/Fast3dWindow.cpp', 'bool Fast3dWindow::MouseButtonDown(int button) {',
       'bool Fast3dWindow::MouseButtonDown(int button) {\n' + '    auto craftVars=Ship::Context::GetInstance()->GetConsoleVariables();\n    if(craftVars->GetInteger("gMods.SoHCraft.NativeUiActive",0) && (button==static_cast<int>(Ship::MouseBtn::LUS_MOUSE_BTN_LEFT)||button==static_cast<int>(Ship::MouseBtn::LUS_MOUSE_BTN_RIGHT)))\n        craftVars->SetInteger("gMods.SoHCraft.NativeUiPressed",craftVars->GetInteger("gMods.SoHCraft.NativeUiPressed",0)|16);\n')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       's32 func_8083EAF0(Player* this, Actor* actor) {',
       's32 func_8083EAF0(Player* this, Actor* actor) {\n    int craftThrow = SoHCraft_ExplosiveShouldThrow(this, actor);\n    if (craftThrow >= 0) return craftThrow;')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '        heldActor->velocity.y = velocityY;\n        func_80834644(play, this);',
       '        heldActor->velocity.y = velocityY;\n        SoHCraft_ReleaseExplosive(this, heldActor, 1);\n        func_80834644(play, this);')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            heldActor->speedXZ = 0.0f;\n            func_80834644(play, this);\n            if (heldActor->id == ACTOR_EN_BOM_CHU && !CVarGetInteger(CVAR_ENHANCEMENT("DisableFirstPersonChus"), 0)) {',
       '            heldActor->speedXZ = 0.0f;\n            int craftExplosive = SoHCraft_ReleaseExplosive(this, heldActor, 0);\n            func_80834644(play, this);\n            if (!craftExplosive && heldActor->id == ACTOR_EN_BOM_CHU && !CVarGetInteger(CVAR_ENHANCEMENT("DisableFirstPersonChus"), 0)) {')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            SoHCraft_SyncHeldStick(play, this);',
       '            SoHCraft_SyncHeldStick(play, this);\n            SoHCraft_SyncHeldExplosive(play, this);')
shutil.copytree(source / 'soh/soh/Enhancements/SoHCraft', checkout / 'soh/soh/Enhancements/SoHCraft', dirs_exist_ok=True)
print('SoHCraft adapter installed in', checkout)


# Minecraft sword hits carry their own animation identity and aim from the current orb origin.
for rel,header in [('ovl_Boss_Ganon/z_boss_ganon.c','z_boss_ganon.h'),('ovl_En_Fhg_Fire/z_en_fhg_fire.c','z_en_fhg_fire.h')]:
    change('soh/src/overlays/actors/'+rel,'#include "'+header+'"','#include "'+header+'"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_Boss_Ganon/z_boss_ganon.c',
    '                        this->unk_1A4++;',
    '                        SoHCraft_AimOrb(&this->actor, &ganondorf->unk_1FC, acHitInfo);\n                        this->unk_1A4++;')
change('soh/src/overlays/actors/ovl_Boss_Ganon/z_boss_ganon.c',
    '                            if (player->meleeWeaponAnimation >= 0x18) {',
    '                            if (SoHCraft_SwordHit(acHitInfo) == 2 || (!SoHCraft_SwordHit(acHitInfo) && player->meleeWeaponAnimation >= 0x18)) {')
change('soh/src/overlays/actors/ovl_Boss_Ganon/z_boss_ganon.c',
    '                    this->unk_1F0.z = this->unk_1F0.z + ((this->unk_1F0.z - this->actor.world.pos.z) * 100.0f);',
    '                    this->unk_1F0.z = this->unk_1F0.z + ((this->unk_1F0.z - this->actor.world.pos.z) * 100.0f);\n                    if (SoHCraft_SwordHit(acHitInfo)) this->unk_1F0 = dorf->unk_1FC;')
change('soh/src/overlays/actors/ovl_En_Fhg_Fire/z_en_fhg_fire.c',
    '                        this->work[FHGFIRE_FIRE_MODE] = FHGFIRE_LIGHT_BLUE;',
    '                        SoHCraft_AimOrb(&this->actor, &bossGnd->targetPos, hurtbox);\n                        this->work[FHGFIRE_FIRE_MODE] = FHGFIRE_LIGHT_BLUE;')
change('soh/src/overlays/actors/ovl_En_Fhg_Fire/z_en_fhg_fire.c',
    '                            if (!canBottleReflect2 && (player->meleeWeaponAnimation >= 24)) {',
    '                            if (!canBottleReflect2 && (SoHCraft_SwordHit(hurtbox) == 2 || (!SoHCraft_SwordHit(hurtbox) && player->meleeWeaponAnimation >= 24))) {')

# Anchor session transport and separate co-op save namespace.
anchor_header=checkout/'soh/soh/Network/Anchor/Anchor.h'
if 'void BeginSoHCraftTransport' not in anchor_header.read_text(encoding='utf-8'):
    change('soh/soh/Network/Anchor/Anchor.h', '    uint32_t ownClientId;', '    // SoHCraft carries Anchor messages over the authenticated Minecraft session.\n    std::function<void(nlohmann::json)> sohcraftTransport;\n    void BeginSoHCraftTransport(uint32_t clientId,std::function<void(nlohmann::json)> send);\n    void EndSoHCraftTransport();\n    uint32_t ownClientId;')
text=anchor_header.read_text(encoding='utf-8')
duplicate='    // SoHCraft carries Anchor messages over the authenticated Minecraft session.\n    std::function<void(nlohmann::json)> sohcraftTransport;\n    void BeginSoHCraftTransport(uint32_t clientId,std::function<void(nlohmann::json)> send);\n    void EndSoHCraftTransport();\n'
if text.count('std::function<void(nlohmann::json)> sohcraftTransport;')>1:
    anchor_header.write_text(text.replace(duplicate,''),encoding='utf-8')
change('soh/soh/Network/Anchor/Anchor.cpp', 'void Anchor::SendJsonToRemote(nlohmann::json payload) {', 'void Anchor::SendJsonToRemote(nlohmann::json payload) {\n    if (sohcraftTransport) { payload["clientId"] = ownClientId; sohcraftTransport(std::move(payload)); return; }')
# Native Link players use Anchor's real skeleton; Steve players use Minecraft's capture.
anchor_path=checkout/'soh/soh/Network/Anchor/Anchor.cpp'
anchor_text=anchor_path.read_text(encoding='utf-8')
anchor_text=anchor_text.replace('    if (sohcraftTransport) return; // Minecraft already renders the remote Steve players.\n','')
anchor_path.write_text(anchor_text,encoding='utf-8')
change('soh/soh/Network/Anchor/Anchor.cpp', '        spawningDummyPlayerForClientId = clientId;',
       '        if (sohcraftTransport && (client.sohcraftSteve || !client.sohcraftPoseAt)) continue;\n        spawningDummyPlayerForClientId = clientId;')
change('soh/soh/SaveManager.cpp', '#include "SaveManager.h"', '#include "SaveManager.h"\n#include "Enhancements/SoHCraft/AnchorSession.h"')
path = checkout / 'soh/soh/SaveManager.cpp'
text = path.read_text(encoding='utf-8')
text = text.replace('const std::filesystem::path sSavePath(Ship::Context::GetPathRelativeToAppDirectory("Save"));', 'const std::filesystem::path sSavePath(sohcraft::SaveDirectory());')
text = text.replace('Ship::Context::GetPathRelativeToAppDirectory("Save") +\n            ("/file"', 'sohcraft::SaveDirectory().string() +\n            ("/file"')
path.write_text(text, encoding='utf-8')
anchor = checkout / 'soh/soh/Network/Anchor/Anchor.cpp'
text = anchor.read_text(encoding='utf-8')
if 'void Anchor::BeginSoHCraftTransport' not in text:
    text += (source/'soh/soh/Enhancements/SoHCraft/AnchorMethods.inc').read_text(encoding='utf-8')
    anchor.write_text(text, encoding='utf-8')
change('soh/soh/Network/Anchor/Anchor.h', '#include <queue>', '#include <queue>\n#include <atomic>\n#include <functional>')
change('soh/soh/Network/Anchor/Anchor.h', '    std::function<void(nlohmann::json)> sohcraftTransport;', '    std::function<void(nlohmann::json)> sohcraftTransport;\n    std::atomic_bool sohcraftSaveRequested{false};')
change('soh/soh/Network/Anchor/HookHandlers.cpp', '        if (sectionID == 0) {\n            SendPacket_UpdateTeamState();\n        }', '        if (sectionID == 0) {\n            if (sohcraftTransport) sohcraftSaveRequested.store(true);\n            else SendPacket_UpdateTeamState();\n        }')
change('soh/soh/Network/Anchor/Packets/AllClientState.cpp', '            CVarSetInteger(CVAR_REMOTE_ANCHOR("LastClientId"), ownClientId);\n            Ship::Context::GetInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();', '            if (!sohcraftTransport) {\n                CVarSetInteger(CVAR_REMOTE_ANCHOR("LastClientId"), ownClientId);\n                Ship::Context::GetInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();\n            }')

change('soh/soh/Network/Anchor/Anchor.h','    s32 linkAge;',
       '    s32 linkAge = 1;\n    bool sohcraftSteve = true;\n    uint32_t sohcraftWorld = 0;\n    uint64_t sohcraftPoseAt = 0;')
change('soh/soh/Network/Anchor/Packets/PlayerUpdate.cpp','    for (auto& [clientId, client] : clients) {\n        if (client.sceneNum == gPlayState->sceneNum && client.online && client.isSaveLoaded && !client.self) {\n            payload["targetClientId"]',
       '    if (sohcraftTransport) { SendJsonToRemote(payload); return; }\n    for (auto& [clientId, client] : clients) {\n        if (client.sceneNum == gPlayState->sceneNum && client.online && client.isSaveLoaded && !client.self) {\n            payload["targetClientId"]')
change('soh/soh/Network/Anchor/Packets/PlayerUpdate.cpp','        if (client.linkAge != payload.value("linkAge", (s32)LINK_AGE_ADULT)) {',
       '        if (sohcraftTransport) {\n            bool steve = payload.value("sohcraftSteve", true);\n            if (!client.sohcraftPoseAt || client.sohcraftSteve != steve) shouldRefreshActors = true;\n            client.sohcraftSteve = steve;\n            client.sohcraftWorld = payload.value("sohcraftWorld", 0u);\n            client.sohcraftPoseAt = GetTickCount64();\n        }\n        if (client.linkAge != payload.value("linkAge", (s32)LINK_AGE_ADULT)) {')
change('soh/soh/Network/Anchor/DummyPlayer.cpp','#include "soh/Enhancements/nametag.h"',
       '#include "soh/Enhancements/nametag.h"\n#include "soh/Enhancements/SoHCraft/Coordinates.h"\n#include "soh/Enhancements/SoHCraft/CoopPolicy.h"\n#include "soh/ResourceManagerHelpers.h"\n#include "soh/OTRGlobals.h"')
dummy_path=checkout/'soh/soh/Network/Anchor/DummyPlayer.cpp'
dummy_text=dummy_path.read_text(encoding='utf-8')
for header in ['soh/Enhancements/SoHCraft/Coordinates.h','soh/Enhancements/SoHCraft/CoopPolicy.h','soh/ResourceManagerHelpers.h','soh/OTRGlobals.h']:
    include='#include "'+header+'"\n'
    if dummy_text.count(include)>1:
        first=dummy_text.index(include)+len(include)
        dummy_text=dummy_text[:first]+dummy_text[first:].replace(include,'')
dummy_path.write_text(dummy_text,encoding='utf-8')
original_guard='    if (client.sceneNum != gPlayState->sceneNum || !client.online || !client.isSaveLoaded) {'
new_guard='    if ((Anchor::Instance->sohcraftTransport && !sohcraft::CoopLinkVisible(client.sohcraftSteve, client.sohcraftWorld,\n        sohcraft::WorldId(0, play->sceneNum, LINK_IS_ADULT, ResourceMgr_IsSceneMasterQuest(play->sceneNum)), client.sohcraftPoseAt, GetTickCount64())) ||\n        client.sceneNum != gPlayState->sceneNum || !client.online || !client.isSaveLoaded) {'
if new_guard not in dummy_text:
    if dummy_text.count(original_guard)!=2:raise SystemExit('Missing Anchor dummy visibility guards')
    dummy_path.write_text(dummy_text.replace(original_guard,new_guard),encoding='utf-8')
# Player_Draw also draws Anchor's remote actors: hide only the local replacement.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c','        if (SoHCraft_ReplacesPlayer()) {',
       '        if (thisx == &GET_PLAYER(play2)->actor && SoHCraft_ReplacesPlayer()) {')

# Native tool simulation, with the launch frame aligned to the Minecraft view.
# Market ReDeads carry the original no-freeze flag. Override only while Steve
# owns this scene; both original scream paths retain all other native checks.
change('soh/src/overlays/actors/ovl_En_Rd/z_en_rd.c', '#include "z_en_rd.h"',
       '#include "z_en_rd.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_En_Rd/z_en_rd.c',
       'if (!(this->unk_312 & PLAYER_STATE2_GRABBED_BY_ENEMY) &&',
       'if ((!(this->unk_312 & PLAYER_STATE2_GRABBED_BY_ENEMY) || SoHCraft_MarketReDeadFreeze()) &&')
change('soh/src/overlays/actors/ovl_En_Rd/z_en_rd.c',
       'if (!(this->unk_312 & 0x80) && GameInteractor_Should(VB_REDEAD_GIBDO_FREEZE_LINK, true, this)) {',
       'if ((!(this->unk_312 & 0x80) || SoHCraft_MarketReDeadFreeze()) && GameInteractor_Should(VB_REDEAD_GIBDO_FREEZE_LINK, true, this)) {')
change('soh/src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c', '#include "z_arms_hook.h"',
       '#include "z_arms_hook.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c',
       '        ArmsHook_SetupAction(this, ArmsHook_Shoot);',
       '        SoHCraft_ToolLaunch(&this->actor);\n        ArmsHook_SetupAction(this, ArmsHook_Shoot);')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            boomerang->moveTo = this->focusActor;',
       '            SoHCraft_ToolLaunch(&boomerang->actor);\n            boomerang->moveTo = this->focusActor;')
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            SoHCraft_SyncHeldExplosive(play, this);',
       '            SoHCraft_SyncHeldExplosive(play, this);\n            SoHCraft_SyncHookshot(play, this);')
# Keep the original tip/collider update even when the Minecraft-held model
# replaces the idle native tip. Only the emitted geometry/chain anchor changes.
change('soh/src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c',
       '        Gfx_SetupDL_25Opa(play->state.gfxCtx);',
       '        sp78 = player->unk_3C8;\n        if (SoHCraft_HookshotDraw(play, this, &sp78)) {\n        Gfx_SetupDL_25Opa(play->state.gfxCtx);')
change('soh/src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c',
       '        Math_Vec3f_Diff(&player->unk_3C8, &this->actor.world.pos, &sp78);',
       '        Math_Vec3f_Diff(&sp78, &this->actor.world.pos, &sp78);')
change('soh/src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c',
       '        gSPDisplayList(POLY_OPA_DISP++, gLinkAdultHookshotChainDL);',
       '        gSPDisplayList(POLY_OPA_DISP++, gLinkAdultHookshotChainDL);\n        }')

# Permit only a validated Minecraft hookshot/longshot click through the native
# water item gate; the original Link path and all other items retain the gate.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '        if ((itemAction == PLAYER_IA_NONE) || !(this->stateFlags1 & PLAYER_STATE1_IN_WATER) ||',
       '        if (SoHCraft_HookshotWaterUse(this, itemAction) || (itemAction == PLAYER_IA_NONE) || !(this->stateFlags1 & PLAYER_STATE1_IN_WATER) ||')

# Swimming normally omits upper-body item updates. Keep the original equip and
# hook pull state machine ticking for Steve's scoped underwater tool use.
for action in ['8084D610', '8084D84C', '8084DAB4']:
    declaration = f'void Player_Action_{action}(Player* this, PlayState* play) {{'
    change('soh/src/overlays/actors/ovl_player_actor/z_player.c', declaration,
           declaration + '\n    if (SoHCraft_WaterHookActive(this) && Player_UpdateUpperBody(this, play)) return;')

# Disabled underwater C-button HUD slots must not immediately unequip the
# validated Minecraft hook. Preserve the original checks for every other item.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '            if (!Player_ItemIsInUse(this, B_BTN_ITEM) && !Player_ItemIsInUse(this, C_BTN_ITEM(0)) &&',
       '            if (!SoHCraft_WaterHookActive(this) && !Player_ItemIsInUse(this, B_BTN_ITEM) && !Player_ItemIsInUse(this, C_BTN_ITEM(0)) &&')
# A real grapple is a valid submerged action; do not replace it with swim idle.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c',
       '    if ((Player_Action_80845668 != this->actionFunc) && (Player_Action_8084BDFC != this->actionFunc)) {',
       '    if (!(SoHCraft_WaterHookActive(this) && (this->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT)) &&\n        (Player_Action_80845668 != this->actionFunc) && (Player_Action_8084BDFC != this->actionFunc)) {')

# Terrain mining: a generic Fast3D clip callback and a scoped room-geometry tag.
change('libultraship/include/fast/interpreter.h', '    uint8_t clip_rej;','    uint8_t clip_rej;\n    float world[3]{}; // pre-projection modelview coordinates for optional world clipping')
change('libultraship/include/fast/interpreter.h', 'struct RawTexMetadata {','inline bool (*gWorldTriangleClipper)(const LoadedVertex*, std::vector<LoadedVertex>&) = nullptr;\ninline constexpr uint32_t kWorldClipGeometry = 0x10000;\n\nstruct RawTexMetadata {')
change('libultraship/src/fast/interpreter.cpp', '        if (mRsp->geometry_mode & G_LIGHTING_POSITIONAL) {', '        if ((mRsp->geometry_mode & G_LIGHTING_POSITIONAL) || (gWorldTriangleClipper && (mRsp->extra_geometry_mode & kWorldClipGeometry))) {')
change('libultraship/src/fast/interpreter.cpp', '        x = AdjXForAspectRatio(x);', '        std::copy_n(world_pos,3,d->world);\n        x = AdjXForAspectRatio(x);')
change('libultraship/src/fast/interpreter.cpp', '    // if (rand()%2) return;', '''    // Optional room mesh subtraction; the normal Fast3D material path draws each piece.
    static thread_local bool emittingClip = false;
    if (!is_rect && !emittingClip && gWorldTriangleClipper && (mRsp->extra_geometry_mode & kWorldClipGeometry)) {
        LoadedVertex source[] = {*v1,*v2,*v3}; std::vector<LoadedVertex> pieces;
        if (gWorldTriangleClipper(source,pieces)) {
            LoadedVertex saved[3];std::copy_n(mRsp->loaded_vertices+MAX_VERTICES,3,saved);
            emittingClip=true;
            for(size_t i=0;i+2<pieces.size();i+=3) {
                std::copy_n(pieces.data()+i,3,mRsp->loaded_vertices+MAX_VERTICES);
                GfxSpTri1(MAX_VERTICES,MAX_VERTICES+1,MAX_VERTICES+2,false);
            }
            emittingClip=false;std::copy_n(saved,3,mRsp->loaded_vertices+MAX_VERTICES);return;
        }
    }''')
change('soh/src/code/z_room.c', '        sRoomDrawHandlers[room->meshHeader->base.type](play, room, flags);', '''        OPEN_DISPS(play->state.gfxCtx);
        gSPExtraGeometryMode(POLY_OPA_DISP++,0,0x10000);
        gSPExtraGeometryMode(POLY_XLU_DISP++,0,0x10000);
        sRoomDrawHandlers[room->meshHeader->base.type](play, room, flags);
        gSPExtraGeometryMode(POLY_OPA_DISP++,0x10000,0);
        gSPExtraGeometryMode(POLY_XLU_DISP++,0x10000,0);
        CLOSE_DISPS(play->state.gfxCtx);''')
change('soh/src/code/z_bgcheck.c','#include "vt.h"','#include "vt.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
for before, after in [
    ('    return Math3D_TriChkPointParaYIntersectDist(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, z,\n                                                x, yIntersect, chkDist);',
     '    return Math3D_TriChkPointParaYIntersectDist(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, z,\n                                                x, yIntersect, chkDist) && !SoHCraft_TerrainDug(poly,vtxList,x,*yIntersect,z);'),
    ('    return Math3D_TriChkPointParaYIntersectInsideTri(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz,\n                                                     poly->dist, z, x, yIntersect, chkDist);',
     '    return Math3D_TriChkPointParaYIntersectInsideTri(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz,\n                                                     poly->dist, z, x, yIntersect, chkDist) && !SoHCraft_TerrainDug(poly,vtxList,x,*yIntersect,z);'),
    ('    return Math3D_TriChkPointParaXIntersect(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, y, z,\n                                            xIntersect);',
     '    return Math3D_TriChkPointParaXIntersect(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, y, z,\n                                            xIntersect) && !SoHCraft_TerrainDug(poly,vtxList,*xIntersect,y,z);'),
    ('    return Math3D_TriChkPointParaZIntersect(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, x, y,\n                                            zIntersect);',
     '    return Math3D_TriChkPointParaZIntersect(&polyVerts[0], &polyVerts[1], &polyVerts[2], nx, ny, nz, poly->dist, x, y,\n                                            zIntersect) && !SoHCraft_TerrainDug(poly,vtxList,x,y,*zIntersect);'),
    ('    Math3D_LineSplitRatio(posA, posB, planeDistA / planeDistDelta, planeIntersect);',
     '    Math3D_LineSplitRatio(posA, posB, planeDistA / planeDistDelta, planeIntersect);\n    if(SoHCraft_TerrainDug(poly,vtxList,planeIntersect->x,planeIntersect->y,planeIntersect->z))return false;'),
]: change('soh/src/code/z_bgcheck.c',before,after)

# Co-op NPCs retain ownership of actor-paused dialogue until their walk finishes.
change('soh/src/overlays/actors/ovl_En_Md/z_en_md.c', '#include "z_en_md.h"',
       '#include "z_en_md.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_En_Md/z_en_md.h', '    /* 0x02BE */ Vec3s morphTable[17];',
       '    /* 0x02BE */ Vec3s morphTable[17];\n    u8 sohcraftPostDekuWalk; // Local dialogue ownership, independent of shared flags.')
change('soh/src/overlays/actors/ovl_En_Md/z_en_md.c', '    Actor* actorToBlock = &GET_PLAYER(play)->actor;', '''    Actor* actorToBlock = &GET_PLAYER(play)->actor;
    // A remote player's completed gate must also release an already spawned Mido.
    // Never interrupt this player's conversation or item exchange.
    if (SoHCraft_InCoopSave() && this->interactInfo.talkState == NPC_TALK_STATE_IDLE &&
        play->msgCtx.msgLength == 0 && !(player->stateFlags1 & PLAYER_STATE1_TALKING)) {
        if (play->sceneNum == SCENE_KOKIRI_FOREST &&
            Flags_GetEventChkInf(EVENTCHKINF_SPOKE_TO_MIDO_AFTER_DEKU_TREES_DEATH)) {
            Actor_Kill(&this->actor);
            return;
        }
        if ((play->sceneNum == SCENE_KOKIRI_FOREST &&
             Flags_GetEventChkInf(EVENTCHKINF_SHOWED_MIDO_SWORD_SHIELD) &&
             !GameInteractor_Should(VB_MIDO_CONSIDER_DEKU_TREE_DEAD, CHECK_QUEST_ITEM(QUEST_KOKIRI_EMERALD))) ||
            (play->sceneNum == SCENE_LOST_WOODS &&
             Flags_GetEventChkInf(EVENTCHKINF_PLAYED_SARIAS_SONG_FOR_MIDO_AS_ADULT))) {
            EnMd_SetAnimSequence(this, 3);
            EnMd_UpdateAnimSequence(this);
            this->waypoint = 1;
            this->actionFunc = EnMd_Walk;
            this->actor.speedXZ = 1.5f;
            return;
        }
    }''')
change('soh/src/overlays/actors/ovl_En_Md/z_en_md.c',
       '        this->interactInfo.talkState == NPC_TALK_STATE_ACTION) {\n        if (GameInteractor_Should',
       '        this->interactInfo.talkState == NPC_TALK_STATE_ACTION) {\n        this->sohcraftPostDekuWalk = SoHCraft_InCoopSave() && this->actor.textId == 0x1045;\n        if (GameInteractor_Should')
change('soh/src/overlays/actors/ovl_En_Md/z_en_md.c',
       '        !Flags_GetEventChkInf(EVENTCHKINF_SPOKE_TO_MIDO_AFTER_DEKU_TREES_DEATH) &&\n        (play->sceneNum == SCENE_KOKIRI_FOREST)) {\n        Message_CloseTextbox(play);',
       '        (!Flags_GetEventChkInf(EVENTCHKINF_SPOKE_TO_MIDO_AFTER_DEKU_TREES_DEATH) || this->sohcraftPostDekuWalk) &&\n        (play->sceneNum == SCENE_KOKIRI_FOREST)) {\n        Message_CloseTextbox(play);')
# Routine background synchronization remains silent in the SoHCraft transport.
change('soh/soh/Network/Anchor/Packets/UpdateTeamState.cpp',
       '        Notification::Emit({\n            .message = "Save updated from team",\n        });',
       '        if (!sohcraftTransport) Notification::Emit({\n            .message = "Save updated from team",\n        });')

# Preserve base-game web burning and spin effects, with bridge-owned contact/state only.
change('soh/src/overlays/actors/ovl_Bg_Ydan_Sp/z_bg_ydan_sp.c','#include "z_bg_ydan_sp.h"','#include "z_bg_ydan_sp.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_Bg_Ydan_Sp/z_bg_ydan_sp.c','if (Player_IsBurningStickInRange(play, &webPos, 70.0f, 50.0f) != 0)', 'if (Player_IsBurningStickInRange(play, &webPos, 70.0f, 50.0f) != 0 || SoHCraft_BurningWebContact(&this->dyna.actor))')
change('soh/src/overlays/actors/ovl_Bg_Ydan_Sp/z_bg_ydan_sp.c','if (fabsf(sp30.x) < 100.0f && sp30.z < 1.0f && sp30.y < 200.0f)', 'if ((fabsf(sp30.x) < 100.0f && sp30.z < 1.0f && sp30.y < 200.0f) || SoHCraft_BurningWebContact(&this->dyna.actor))')
change('soh/src/overlays/actors/ovl_En_M_Thunder/z_en_m_thunder.c','#include "z_en_m_thunder.h"','#include "z_en_m_thunder.h"\n#include "soh/Enhancements/SoHCraft/SoHCraft.h"')
change('soh/src/overlays/actors/ovl_En_M_Thunder/z_en_m_thunder.c','    this->actionFunc(this, play);','    SoHCraft_SyncSpin(thisx);\n    this->actionFunc(this, play);')
# A replaced player's latest support can differ from Player's cached floor type.
change('soh/src/overlays/actors/ovl_player_actor/z_player.c','    if ((sFloorType == 6) || (sFloorType == 9)) {\n        sp34 = 0;', '    s32 landingFloor = SoHCraft_LandingFloorType(this, sFloorType);\n    if ((landingFloor == 6) || (landingFloor == 9)) {\n        sp34 = 0;')
