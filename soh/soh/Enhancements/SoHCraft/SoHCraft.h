#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// Called just before SoH processes an interpolated display frame.
void SoHCraft_Present(void);
int SoHCraft_IsDriving(void);
int SoHCraft_InCoopSave(void);
// ShipwrightOnline puppets of remote players that Minecraft already draws as Steve.
int SoHCraft_HidesRemotePlayer(const char* nickname);
// Ignore only original static surfaces removed by this world's terrain mask.
int SoHCraft_TerrainDug(void* poly,void* vertices,float x,float y,float z);
// Optional Minecraft setting permits Market's original no-scream actors to freeze Steve.
int SoHCraft_MarketReDeadFreeze(void);
int SoHCraft_ReplacesPlayer(void);
// Draw the local Minecraft skin/equipment in Zelda's inventory framebuffer.
int SoHCraft_DrawInventoryPlayer(void* play);
int SoHCraft_UsesMinecraftHud(void);
// Insert Steve's view overlay before Zelda draws its original HUD and messages.
void SoHCraft_DrawMinecraftOverlay(void* play);
int SoHCraft_HasReflectingShield(void);
int SoHCraft_OwnsShield(void);
int SoHCraft_ShieldAllowsAttack(void* at, void* ac);
// Refresh the Minecraft guard before native AT/AC collision uses last tick's lists.
void SoHCraft_BeforeCollision(void);
void SoHCraft_SyncSpin(void* actor);
int SoHCraft_LandingFloorType(void* player,int original);
int SoHCraft_BurningWebContact(void* actor);
// Place Link before native collision, NPC and Navi updates read his position.
void SoHCraft_BeforePlayerUpdate(void);
// Reconcile Minecraft support after the native floor query, before floor effects.
void SoHCraft_SyncFloorContact(void* play, void* player);
float SoHCraft_PlayerWallRadius(float nativeRadius);
// Merge native contextual actions/shield into the player input after input blocking.
void SoHCraft_ApplyPlayerInput(void* input);
void SoHCraft_ApplyDialogueInput(void* play);
void SoHCraft_ApplyOcarinaInput(void* input);
void SoHCraft_DrawPlayerItems(void* play, void* player);
// Restore the Minecraft-held stick tip after the hidden native skeleton draws.
void SoHCraft_SyncHeldStick(void* play, void* player);
// Scoped to Minecraft-owned live bombs/Bombchus; -1 keeps Zelda's normal choice.
int SoHCraft_ExplosiveShouldThrow(void* player, void* actor);
int SoHCraft_ReleaseExplosive(void* player, void* actor, int throwing);
void SoHCraft_SyncHeldExplosive(void* play, void* player);
// Align original Zelda tool actors with Steve's eye, leaving their simulation native.
int SoHCraft_HookshotWaterUse(void* player,int itemAction);
int SoHCraft_WaterHookActive(void* player);
void SoHCraft_SyncHookshot(void* play, void* player);
void SoHCraft_ToolLaunch(void* actor);
// Updates only the rendered chain endpoint; returns zero to omit held/near-eye
// geometry after the original hook collider has already been updated.
int SoHCraft_HookshotDraw(void* play,void* actor,void* chainAnchor);
// Synthetic sword collider ownership, retained until the actor consumes its hit next tick.
int SoHCraft_SwordHit(void* info);
void SoHCraft_AimOrb(void* actor, void* target, void* info);
void SoHCraft_CombatBeforeDamage(void);
void SoHCraft_CombatAfterDamage(void);
// Capture camera-relative sky model matrices while the native draw builds them.
void SoHCraft_RecordSkyMatrix(void* matrix);
// Called before native dynamic terrain is rebuilt and actors move against it.
void SoHCraft_UpdateBlockCollision(void* play);
#ifdef __cplusplus
}
#include <z64.h>
#include <unordered_map>
void SoHCraft_AdjustMatrices(std::unordered_map<Mtx*, MtxF>& matrices);
#endif
