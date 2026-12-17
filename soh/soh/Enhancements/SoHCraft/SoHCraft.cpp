#include "SoHCraft.h"
#ifdef _WIN32
#define NOMINMAX
#include "Link.h"
#include "Collision.h"
#include "TerrainDamage.h"
#include "fast/interpreter.h"
#include "BlockRenderer.h"
#include "BlockCollision.h"
#include "Footsteps.h"
#include "ActorBodies.h"
#include "PlayerAttachment.h"
#include "SharedHealth.h"
#include "ShieldGeometry.h"
#include "NativeUi.h"
#include "NativeExplosives.h"
#include "KeyBindings.h"
#include "NativeCucco.h"
#include "NativeBoots.h"
#include "NativeTools.h"
#include "FallMotion.h"
#include "NativeTraversal.h"
#include "NativeHorse.h"
#include "EnemyMovement.h"
#include "UnderwaterPickup.h"
#include "NativeVault.h"
#include "VaultJumpInput.h"
#include "ZeldaInventory.h"
#include "SaveProfile.h"
#include "ZeldaWeapons.h"
#include "SwordCombat.h"
#include <filesystem>
#include <atomic>
#include "CameraPolicy.h"
#include "CameraRelativeMatrices.h"
#include "AutoLauncher.h"
#include "CoopSession.h"
#include "soh/Enhancements/AutoTest/AutoTest.h"
#include "soh/ShipInit.hpp"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/OTRGlobals.h"
#include <ship/Context.h>
#include <ship/controller/controldeck/ControlDeck.h>
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "fast/Fast3dWindow.h"
#include <array>
#include <set>
#include <algorithm>
#include <cstdio>
#include <unordered_map>
extern "C" {
#include "functions.h"
#include "variables.h"
#include "macros.h"
#include "src/overlays/actors/ovl_En_Boom/z_en_boom.h"
#include "src/overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "src/overlays/actors/ovl_En_M_Thunder/z_en_m_thunder.h"
extern PlayState* gPlayState;
extern Vec3f sGetItemRefPos;
s32 CollisionPoly_CheckYIntersect(CollisionPoly*,Vec3s*,f32,f32,f32*,f32);
int16_t OTRGetRectDimensionFromLeftEdge(float);
int16_t OTRGetRectDimensionFromRightEdge(float);
s32 CollisionCheck_SetATvsAC(PlayState*,Collider*,ColliderInfo*,Vec3f*,Collider*,ColliderInfo*,Vec3f*,Vec3f*);
s32 func_80843E64(PlayState*,Player*);
s8 Player_ItemToItemAction(s32);
s32 Player_UpperAction_ChangeHeldItem(Player*,PlayState*);
void Player_PlaySteppingSfx(Player*,f32);
s32 func_808350A4(PlayState*,Player*);
void Player_UseItem(PlayState*,Player*,s32);
void Player_Action_80850AEC(Player*,PlayState*);
void Player_Action_8084411C(Player*,PlayState*);
void Player_Action_8084BBE4(Player*,PlayState*);
void Player_Action_8084BDFC(Player*,PlayState*);
void Player_Action_80845668(Player*,PlayState*);
s32 Player_ActionToModelGroup(Player*,s32);
void Player_InitItemActionWithAnim(PlayState*,Player*,s8);
s32 Player_SetupAction(PlayState*,Player*,PlayerActionFunc,s32);
void Player_Action_Idle(Player*,PlayState*);
void Player_Action_8084DC48(Player*,PlayState*);
void func_8083D330(PlayState*,Player*);
extern OcarinaSongInfo gOcarinaSongNotes[];
}

namespace sohcraft {
namespace {
constexpr char Enabled[] = "gMods.SoHCraft.Enabled";
constexpr int InputBlocker = 0x534f48;
proto::McState mc{};
BlockRenderer renderer;
TerrainDamage terrain;
std::uint64_t collisionTerrainRevision=~0ull;
BlockCollision blockCollision;
CameraRelativeMatrices skyMatrices;
AutoLauncher autoLauncher;
bool driving = false, previousDriving = false, suspended = true, priorSuspended = true;
bool nativePlayer = false, priorNativePlayer = false;
bool toggledKey = false, menuKey = false;
bool inventoryKey=false,pausePending=false;
bool interactKey=false;
NativeKeyBindings keyBinds;
// The ocarina hook reads the cancel key outside Frame().
std::atomic<int> ocarinaCancelVk{'G'};
bool BoundDown(unsigned action) {
    int key=keyBinds.Get(action);
    return key && (::GetAsyncKeyState(key)&0x8000);
}
ImGuiKey VkToImGuiKey(int key) {
    if(key>='A' && key<='Z') return static_cast<ImGuiKey>(ImGuiKey_A+key-'A');
    if(key>='0' && key<='9') return static_cast<ImGuiKey>(ImGuiKey_0+key-'0');
    if(key>=VK_F1 && key<=VK_F12) return static_cast<ImGuiKey>(ImGuiKey_F1+key-VK_F1);
    if(key==VK_RETURN) return ImGuiKey_Enter;
    if(key==VK_SPACE) return ImGuiKey_Space;
    if(key==VK_TAB) return ImGuiKey_Tab;
    return ImGuiKey_None;
}
// A queued press can be shorter than one native graphics frame.
bool BoundPressedThisFrame(unsigned action,bool newInputFrame) {
    ImGuiKey key=VkToImGuiKey(keyBinds.Get(action));
    return newInputFrame && key!=ImGuiKey_None && ImGui::IsKeyPressed(key,false);
}
bool pauseKeys[256]{};
unsigned consumeAck=0,consumeSession=0;
unsigned pauseButtons=0;
int pauseHorizontal=0,pauseVertical=0;
SharedHealth sharedHealth;
FallMotion fallMotion;
NativeGrabLatch grabLatch;
NativeTraversalKeys traversalKeys;
NativeHorseInput horseInput;
HookRecovery hookRecovery;
Player* hookRecoveryPlayer=nullptr;
ClimbingMirror climbingMirror;
EnemyAwareness enemyAwareness;
bool priorEnemyMovement=false,priorItemAiming=false;
NativeVault vault;
Player* vaultPlayer=nullptr;
ULONGLONG vaultClock=0;
bool vaultKey=false,vaultHandoff=false;
VaultJumpInput vaultJump;
unsigned vaultInputWorld=0,vaultInputTeleport=0;
Player* vaultInputPlayer=nullptr;
proto::InventoryState inventory{};
unsigned inventoryRevision=0,zeldaSelected=ITEM_NONE,zeldaShield=ITEM_NONE;
unsigned itemEquipDelay=0;
std::atomic<unsigned> songTarget{ITEM_NONE};
std::atomic<ULONGLONG> songStarted{0};
std::atomic<bool> ocarinaInputReady{false},ocarinaSongReady{false};
bool itemNeedsActivation=false,itemActionActive=false,toolLockDown=false;
bool hookClickPending=false;
float hookClickYaw=0,hookClickPitch=0;
std::string AssetDirectory() {
    wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,32768);
    auto p=std::filesystem::path(path).parent_path().u8string();return std::string(p.begin(),p.end());
}
bool applyingLanding=false;
unsigned motionTeleport=0;
bool actionDown=false, actionPending=false, actionHeld=false, useNativeRight=false;
ExplosiveUseInput explosiveUseInput;
Player* shieldPlayer=nullptr;int originalShield=PLAYER_SHIELD_NONE;
Player* stickPlayer=nullptr;
bool lastKeys[256]{};
unsigned world = ~0u, epoch = 0, teleport = 0, mcPid = 0;
float yaw = 0, pitch = 0;
CollisionHeader* lastHeader = nullptr;
std::vector<proto::ColTri> staticTris;
proto::Platforms platforms{};
std::vector<RegionKey> queue;
size_t pendingRegion = 0;
RegionKey center{INT_MAX,INT_MAX,INT_MAX};
unsigned refresh = 0;
bool resetMeshes = false;
bool pendingClear = false;
int lastInputFrame = -1;
std::unordered_map<Actor*,unsigned> actorIds;
unsigned nextActorId=1;
std::vector<proto::McEvent> attacks;
struct Attack { Collider collider{};ColliderInfo info{};Actor* target=nullptr;unsigned before=0,swordHit=0; };
std::array<Attack,128> attackSlots;
unsigned attackCount=0;
Actor* spinEffect=nullptr;
bool spinHeld=false,spinRelease=false;
unsigned spinWeapon=ITEM_NONE,spinTicks=0;
ULONGLONG spinUpdated=0;
bool InGame();
void SyncAttachment();
bool ReplacesPlayer();
void Puppet();
bool Vaulting();
bool Riding();
bool RidingView();
bool MinecraftPresentation();
bool MinecraftPosition();
bool TryBeginVault();
bool VaultInputReady();
void TickVault();
void ResetVault();
void RestoreShield();
void UpdateShieldPose();

Point NativeFeet() {
    if(!InGame()) return {};
    const auto& p=GET_PLAYER(gPlayState)->actor.world.pos;
    return {p.x,p.y,p.z};
}

float PartialTick() {
    LARGE_INTEGER now,freq;::QueryPerformanceCounter(&now);::QueryPerformanceFrequency(&freq);
    if(mc.tickQpc<=0 || mc.tickMs<=0 || !std::isfinite(mc.tickMs)) return 1;
    return std::clamp(float((now.QuadPart-mc.tickQpc)*1000.0/(freq.QuadPart*mc.tickMs)),0.0f,1.0f);
}
Point Feet() {
    float a=PartialTick();
    if(mc.tickQpc<=0) return ToZelda({mc.x,mc.y,mc.z},world);
    return ToZelda({mc.prevX+(mc.curX-mc.prevX)*a,mc.prevY+(mc.curY-mc.prevY)*a,mc.prevZ+(mc.curZ-mc.prevZ)*a},world);
}
// Contact flags describe the latest completed physics tick. The rendered feet
// may still be above that contact while interpolating a fast fall or moving web.
Point PhysicsFeet() {
    return mc.tickQpc>0 ? ToZelda({mc.curX,mc.curY,mc.curZ},world) : Feet();
}

double EyeHeight() {
    float a=PartialTick();
    return mc.tickQpc>0 ? mc.tickEyeO+(mc.tickEye-mc.tickEyeO)*a : mc.eyeHeight;
}
Point AvatarFeet() { return Vaulting() ? vault.Position() : MinecraftPosition() ? Feet() : NativeFeet(); }

bool Enemy(Actor* actor) {
    return NativeCombatActor(actor);
}
void Actors() {
    const auto p=GET_PLAYER(gPlayState)->actor.world.pos;
    std::vector<proto::ActorBody> bodies;
    auto records=NativeActorRecords(gPlayState->colChkCtx,{p.x,p.y,p.z},world,actorIds,nextActorId,&bodies);
    Link::Get().WriteActors(records.data(),unsigned(records.size()));
    Link::Get().WriteActorBodies(bodies.data(),unsigned(bodies.size()));
}

// Only this bridge-owned actor is driven by the server's charge state. Its
// original update, collider, display lists, sounds, lighting and magic own the rest.
bool Scripted();
bool LiveSpin() {
    if(!InGame())return false;
    for(auto* a=gPlayState->actorCtx.actorLists[ACTORCAT_ITEMACTION].head;a;a=a->next)
        if(a==spinEffect && a->update)return true;
    return false;
}
void CancelSpin() {
    if(LiveSpin())Actor_Kill(spinEffect);
    if(InGame()) {
        auto* p=GET_PLAYER(gPlayState);
        if(spinEffect) {p->stateFlags1&=~PLAYER_STATE1_CHARGING_SPIN_ATTACK;p->stateFlags2&=~PLAYER_STATE2_SPIN_ATTACKING;}
    }
    spinEffect=nullptr;spinHeld=spinRelease=false;
}
bool SpinEligible(unsigned weapon) {
    return driving && InGame() && !Scripted() && ZeldaSword(weapon) && weapon==zeldaSelected
        && ZeldaItemOwned(inventory,weapon) && !HeldExplosive(*GET_PLAYER(gPlayState))
        && !(mc.flags&(proto::kMcBlocking|proto::kMcSwimming|proto::kMcFlying|proto::kMcScreenOpen|proto::kMcZeldaUse));
}
void BeginSpin(unsigned weapon) {
    if(LiveSpin())return;
    auto* p=GET_PLAYER(gPlayState);auto pos=p->bodyPartsPos[PLAYER_BODYPART_WAIST];
    p->stateFlags2&=~PLAYER_STATE2_SPIN_ATTACKING;
    p->stateFlags1|=PLAYER_STATE1_CHARGING_SPIN_ATTACK;p->unk_858=0;
    unsigned blade=NativeSpinBlade(weapon);
    spinEffect=Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_M_THUNDER,pos.x,pos.y,pos.z,0,0,0,blade|0x200);
    p->stateFlags1&=~PLAYER_STATE1_CHARGING_SPIN_ATTACK;
}
void SyncSpin(Actor* effect) {
    if(effect!=spinEffect)return;
    auto* p=GET_PLAYER(gPlayState);
    if(!SpinEligible(spinWeapon) || (spinHeld && GetTickCount64()-spinUpdated>600)) {CancelSpin();return;}
    if(spinHeld || spinRelease) {
        p->unk_858=spinRelease?(spinTicks>=40?1.0f:spinTicks>=20?0.5f:0.0f):
            spinTicks<20?spinTicks*(0.15f/20):std::min(1.0f,0.5f+(spinTicks-20)*(0.5f/20));
        p->stateFlags1|=PLAYER_STATE1_CHARGING_SPIN_ATTACK;
        if(spinRelease){p->stateFlags2|=PLAYER_STATE2_SPIN_ATTACKING;spinRelease=false;}
    }
}
bool NativeWaterContact(Point feet) {
    WaterBox* box=nullptr;float surface=0;
    return InGame() && WaterBox_GetSurface1(gPlayState,&gPlayState->colCtx,feet.x,feet.z,&surface,&box)
        && feet.y<surface;
}
bool SoftLanding(Player* p) {
    if((mc.flags&proto::kMcInWater) || NativeWaterContact(PhysicsFeet()))return true;
    if(!p->actor.floorPoly || std::abs(PhysicsFeet().y-p->actor.floorHeight)>11)return false;
    auto type=func_80041D4C(&gPlayState->colCtx,p->actor.floorPoly,p->actor.floorBgId);
    auto* floor=DynaPoly_GetActor(&gPlayState->colCtx,p->actor.floorBgId);
    return type==6 || type==9 || (floor && floor->actor.id==ACTOR_BG_YDAN_SP && floor->actor.params==0);
}
void CombatBeforeDamage() {
    attackCount=0;
    if(!InGame()) { attacks.clear();Link::Get().WriteActors(nullptr,0);Link::Get().WriteActorBodies(nullptr,0);return; }
    Actors();
    if(!driving) { attacks.clear();return; }
    auto& ctx=gPlayState->colChkCtx;
    auto inject=[&](Collider* target,ColliderInfo* info,Point pos,unsigned damageFlag,unsigned damage,unsigned swordHit) {
        if(attackCount>=attackSlots.size())return;
        auto& hit=attackSlots[attackCount++];hit={};hit.target=target->actor;hit.before=hit.target->colChkInfo.damage;
        hit.swordHit=swordHit;
        hit.collider.actor=&GET_PLAYER(gPlayState)->actor;hit.collider.atFlags=AT_ON|AT_TYPE_PLAYER;
        hit.info.toucher.dmgFlags=damageFlag;hit.info.toucher.damage=damage;hit.info.toucherFlags=TOUCH_ON;
        Vec3f p{float(pos.x),float(pos.y),float(pos.z)},from=GET_PLAYER(gPlayState)->actor.world.pos;
        CollisionCheck_SetATvsAC(gPlayState,&hit.collider,&hit.info,&from,target,info,&p,&p);
    };
    for(auto& ev:attacks) {
        bool spin=ev.type==proto::kEvZeldaSpin;
        if(attackCount>=attackSlots.size() || !std::isfinite(ev.a) || !std::isfinite(ev.b)||!std::isfinite(ev.c)
            || (!spin && ev.type!=proto::kEvZeldaImpact && ev.a<=0)) continue;
        bool jump=(ev.flags&proto::kHitCritical) && !(ev.flags&proto::kHitProjectile);
        unsigned damageFlag=spin?SpinDamageFlag(ev.weapon,ev.flags):(ev.flags&proto::kHitZelda)?ZeldaDamageFlag(ev.weapon,jump):(ev.flags&proto::kHitFire)?DMG_ARROW_FIRE:
            (ev.flags&proto::kHitProjectile)?DMG_ARROW_NORMAL:ZeldaDamageFlag(ev.weapon==proto::kWeaponUnarmed?ITEM_SWORD_KOKIRI:ITEM_SWORD_MASTER,jump);
        Collider* target=nullptr;ColliderInfo* info=nullptr;Point pos{};double best=1e30;
        std::set<Actor*> spun;
        for(int i=0;i<ctx.colACCount;++i) {
            bool impact=ev.type==proto::kEvZeldaImpact;
            auto* c=ctx.colAC[i];if(!c || !NativeWeaponTarget(c->actor) || (!spin && !impact && (!actorIds.contains(c->actor) || actorIds[c->actor]!=ev.formId)) ||
                !(c->acFlags&AC_ON) || !(c->acFlags&AC_TYPE_PLAYER) || (c->acFlags&(AC_HIT|AC_NO_DAMAGE))) continue;
            BodyElements(c,[&](ColliderInfo& e,Point p,float r,float h){
                if(!(e.bumperFlags&BUMP_ON) || !(e.bumper.dmgFlags&damageFlag) || (e.bumperFlags&BUMP_HIT)) return;
                Point feet=Feet();double d=std::pow(p.x-feet.x,2)+std::pow(p.z-feet.z,2);
                if(spin) {
                    double radius=SpinRadius(ev.flags,LINK_IS_ADULT)*proto::kUnitsPerBlock;
                    if(spun.contains(c->actor)||d>std::pow(radius+r,2)||p.y>feet.y+EyeHeight()*40+12||p.y+h<feet.y-12)return;
                    spun.insert(c->actor);
                    // EnMThunder uses its damage category/table, with zero raw
                    // toucher damage for actors that do not have a damage table.
                    inject(c,&e,{p.x,p.y+h/2,p.z},damageFlag,0,2);return;
                }
                if(impact) {
                    Point at=ToZelda({ev.a,ev.b,ev.c},world);
                    if(!ValidZeldaPosition(at)||std::hypot(at.x-p.x,at.z-p.z)>r+12||at.y<p.y-12||at.y>p.y+h+12)return;
                    d=std::pow(at.x-p.x,2)+std::pow(at.z-p.z,2);
                }
                if(!(ev.flags&proto::kHitProjectile) && d>std::pow(6*proto::kUnitsPerBlock+r,2)) return;
                if(d<best) { best=d;target=c;info=&e;pos={p.x,p.y+h/2,p.z}; }
            });
        }
        // Original Player/EnArrow touchers carry raw damage 1. Enemy tables
        // replace it with that weapon's damage, immunity and effect.
        if(target)inject(target,info,pos,damageFlag,1,
            !(ev.flags&proto::kHitProjectile) && ((ev.flags&proto::kHitZelda)?ZeldaSword(ev.weapon):ev.weapon==proto::kWeaponBlade)?1:0);
    }
    attacks.clear();
}
void CombatAfterDamage() {
    for(unsigned i=0;i<attackCount;++i) {
        auto& hit=attackSlots[i];auto& damage=hit.target->colChkInfo.damage;
        // Preserve the engine's complete result, including per-enemy damage,
        // immunities, effects, hard colliders and native damage modifiers.
        if(damage>hit.before) {
            SPDLOG_INFO("SoHCraft: Minecraft hit Zelda actor {:03X}, accepted damage {}",unsigned(hit.target->id),unsigned(damage));
        }
    }
}

bool Foreground() {
    DWORD pid = 0; ::GetWindowThreadProcessId(::GetForegroundWindow(), &pid);
    return pid == ::GetCurrentProcessId();
}
unsigned CurrentWorld() {
    return WorldId(InCoopSave()?0:gSaveContext.fileNum,gPlayState->sceneNum,LINK_IS_ADULT,ResourceMgr_IsSceneMasterQuest(gPlayState->sceneNum));
}
bool InGame() { return gPlayState && GameInteractor::IsSaveLoaded(true) && GET_PLAYER(gPlayState); }
bool Vaulting() {return vault.active && InGame() && GET_PLAYER(gPlayState)==vaultPlayer;}
bool NativeText() { return InGame() && NativeTextActive(gPlayState->msgCtx); }
bool EnemyMovement() { return InGame() && !NativeText() && NativeEnemyMovement(*GET_PLAYER(gPlayState)); }
bool Riding() { return InGame() && NativeHorseRiding(*GET_PLAYER(gPlayState)); }
bool RidingView() { return Riding() && !NativeText() && !gPlayState->csCtx.state && !Player_InBlockingCsMode(gPlayState,GET_PLAYER(gPlayState)); }
bool HookshotMovement() {
    if(!InGame() || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive())return false;
    auto* p=GET_PLAYER(gPlayState);
    return NativeHookPull(*p) || (hookRecovery.active && hookRecoveryPlayer==p);
}
void TickHookRecovery() {
    if(!InGame() || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive()) {hookRecovery.Reset();hookRecoveryPlayer=nullptr;return;}
    auto* p=GET_PLAYER(gPlayState);
    if(hookRecoveryPlayer!=p){hookRecovery.Reset();hookRecoveryPlayer=p;}
    bool recovery=p->actionFunc==Player_Action_80850AEC || p->actionFunc==Player_Action_8084411C
        || p->actionFunc==Player_Action_8084BBE4 || p->actionFunc==Player_Action_8084BDFC
        || p->actionFunc==Player_Action_80845668
        || (p->stateFlags1&(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE));
    bool approach=(p->actor.bgCheckFlags&1)&&p->actor.wallPoly&&p->ledgeClimbType>=1;
    bool interrupted=NativeText() || gPlayState->transitionTrigger || gPlayState->csCtx.state || p->csAction
        || (p->stateFlags1&(PLAYER_STATE1_DEAD|PLAYER_STATE1_DAMAGED|PLAYER_STATE1_ON_HORSE));
    hookRecovery.Tick(NativeHookPull(*p),recovery,approach,interrupted);
}
bool Traversing() { return InGame() && NativeTraversal(*GET_PLAYER(gPlayState)); }
bool NativeToolHeld() {
    if(!InGame())return false;
    auto action=GET_PLAYER(gPlayState)->heldItemAction;
    return action==PLAYER_IA_HOOKSHOT||action==PLAYER_IA_LONGSHOT||action==PLAYER_IA_BOOMERANG;
}
bool ItemSequence() {
    if(!InGame() || (!itemActionActive&&!NativeToolHeld()&&!HookshotMovement()))return false;
    auto* p=GET_PLAYER(gPlayState);
    if(HeldExplosive(*p))return false;
    return HookshotMovement() || p->unk_6AD || p->actor.parent || (p->stateFlags3&PLAYER_STATE3_FLYING_WITH_HOOKSHOT)
        || (p->stateFlags1&PLAYER_STATE1_CARRYING_ACTOR);
}
bool Scripted() {
    if (!InGame()) return true;
    return NativeText() || Vaulting() || EnemyMovement() || Riding() || Traversing() || ItemSequence() || gPlayState->pauseCtx.state != 0 || gPlayState->transitionTrigger != 0 ||
           gPlayState->csCtx.state != 0 || Player_InBlockingCsMode(gPlayState,GET_PLAYER(gPlayState)) ||
           Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible();
}
bool NativeSequence() {
    if(!InGame() || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive()) return false;
    auto* p=GET_PLAYER(gPlayState);
    return !gPlayState->pauseCtx.state && !gPlayState->transitionTrigger &&
        !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible() &&
        (NativeText() || Vaulting() || EnemyMovement() || Riding() || Traversing() || ItemSequence() || gPlayState->csCtx.state || Player_InBlockingCsMode(gPlayState,p));
}
bool NativeActionAvailable() {
    if(!InGame()) return false;
    auto* p=GET_PLAYER(gPlayState);
    return p->doorType!=PLAYER_DOORTYPE_NONE || p->talkActor || p->interactRangeActor
        || p->rideActor || (p->stateFlags2&(PLAYER_STATE2_DO_ACTION_GRAB|PLAYER_STATE2_DO_ACTION_ENTER));
}
Actor* UnderwaterPickup() {
    if(!driving || !InGame() || Scripted() || (mc.flags&proto::kMcScreenOpen)
        || gPlayState->sceneNum!=SCENE_HYRULE_FIELD) return nullptr;
    Point feet=Feet();
    auto* actor=gPlayState->actorCtx.actorLists[ACTORCAT_ITEMACTION].head;
    for(;actor;actor=actor->next) {
        if(!UnderwaterOcarinaInRange(*actor,feet))continue;
        WaterBox* box=nullptr;float surface=0;
        if(WaterBox_GetSurface1(gPlayState,&gPlayState->colCtx,feet.x,feet.z,&surface,&box)
            && UnderwaterPickupSubmerged(feet,EyeHeight(),surface)) return actor;
    }
    return nullptr;
}
void BeginUnderwaterPickup() {
    if(!UnderwaterPickup())return;
    auto* player=GET_PLAYER(gPlayState);
    // Enter the original active dive phase at Steve's submerged position. The
    // native get-item handler will parent the actor, surface, award its actual
    // item, show its message and trigger Song of Time through the original actor.
    // No inventory, completion flag or randomizer reward is granted here.
    if(player->actionFunc!=Player_Action_8084DC48 || player->av1.actionVar1!=0 || player->av2.actionVar2!=1) {
        Player_SetupAction(gPlayState,player,Player_Action_8084DC48,0);
        func_8083D330(gPlayState,player);
    }
    player->stateFlags1|=PLAYER_STATE1_IN_WATER;
    player->stateFlags1&=~(PLAYER_STATE1_FREEFALL|PLAYER_STATE1_JUMPING);
    player->stateFlags2|=PLAYER_STATE2_UNDERWATER|PLAYER_STATE2_DIVING;
}
bool ItemAiming() {
    if(!ItemSequence() || NativeText() || gPlayState->csCtx.state)return false;
    return NativeToolHeld() || zeldaSelected==ITEM_BOW||zeldaSelected==ITEM_SLINGSHOT
        ||zeldaSelected==ITEM_ARROW_FIRE||zeldaSelected==ITEM_ARROW_ICE||zeldaSelected==ITEM_ARROW_LIGHT;
}
bool NativeView() {
    return InGame() && UsesNativePresentationCamera(gPlayState,GET_PLAYER(gPlayState),NativeText(),
        Vaulting() || ItemAiming() || HookshotMovement() || EnemyMovement() || Riding() || Traversing());
}
bool MinecraftPresentation() {
    return InGame() && CVarGetInteger(Enabled,0) && Link::Get().McAlive() && (mc.flags&proto::kMcInWorld);
}
bool MinecraftPosition() {
    // Native actions may start after the bridge update, before Player_Draw or
    // an interpolated present. Never reuse that tick's driving bit as ownership.
    return driving && !Scripted() && !HookshotMovement();
}
bool ReplacesPlayer() {
    // Character choice persists through focus, input locks, state changes and
    // teleport acknowledgements. They still gate movement and interactions.
    return MinecraftPresentation();
}
bool UsesMinecraftHud() { return MinecraftPresentation() && !NativeView(); }
void Release() {
    Link::Get().PushInput(proto::kInReleaseAll,0);
    std::fill(std::begin(lastKeys),std::end(lastKeys),false);
    auto ctx = Ship::Context::GetRawInstance();
    ctx->GetControlDeck()->UnblockGameInput(InputBlocker);
    ctx->GetWindow()->SetMouseCapture(false);
    CVarSetInteger("gMods.SoHCraft.InputCaptured",0);
}

// Called only for room geometry tagged by Room_Draw. Actors, HUD and Minecraft
// geometry never enter this path. Interpolate UVs, colour, fog and clip position.
void RestoreMinedFloor() {
    if(!InGame())return;
    auto* player=GET_PLAYER(gPlayState);auto& pos=player->actor.world.pos;
    auto* h=gPlayState->colCtx.colHeader;if(!h)return;
    float nearest=std::numeric_limits<float>::infinity();
    for(unsigned i=0;i<h->numPolygons;++i) {
        auto& poly=h->polyList[i];float y;
        if(poly.normal.y<23000 || !PlayerCollisionPolygon(poly.flags_vIA))continue;
        if(CollisionPoly_CheckYIntersect(&poly,h->vtxList,pos.x,pos.z,&y,0) &&
           y>=pos.y-.5f && y<pos.y+1600 && y<nearest)nearest=y;
    }
    if(!std::isfinite(nearest))return;
    pos.y=nearest+.5f;player->actor.prevPos=player->actor.home.pos=pos;player->actor.velocity={};player->fallStartHeight=pos.y;
    ++teleport;driving=false; // Use the normal acknowledged server teleport for the restored floor.
}

bool ClipTerrainTriangle(const Fast::LoadedVertex* vertices,std::vector<Fast::LoadedVertex>& output) {
    float p[9];
    for(int i=0;i<3;++i)for(int a=0;a<3;++a)p[3*i+a]=vertices[i].world[a]/float(UnitsPerBlock);
    auto poly=Clip::FromTriangle(p,p+3,p+6);std::vector<Clip::Poly> pieces;
    if(!terrain.Cut(poly,pieces))return false;
    for(const auto& piece:pieces)for(size_t j=1;j+1<piece.size();++j) {
        const size_t ids[]={0,j,j+1};
        for(auto id:ids) {
            const auto& weights=piece[id].b;Fast::LoadedVertex v{};
            auto blend=[&](auto get){float value=0;for(int k=0;k<3;++k)value+=weights[k]*get(vertices[k]);return value;};
            v.x=blend([](auto& a){return a.x;});v.y=blend([](auto& a){return a.y;});
            v.z=blend([](auto& a){return a.z;});v.w=blend([](auto& a){return a.w;});
            v.u=blend([](auto& a){return a.u;});v.v=blend([](auto& a){return a.v;});
            v.color.r=std::clamp(std::lround(blend([](auto& a){return a.color.r;})),0l,255l);
            v.color.g=std::clamp(std::lround(blend([](auto& a){return a.color.g;})),0l,255l);
            v.color.b=std::clamp(std::lround(blend([](auto& a){return a.color.b;})),0l,255l);
            v.color.a=std::clamp(std::lround(blend([](auto& a){return a.color.a;})),0l,255l);
            if(v.x < -v.w)v.clip_rej|=1;if(v.x>v.w)v.clip_rej|=2;
            if(v.y < -v.w)v.clip_rej|=4;if(v.y>v.w)v.clip_rej|=8;if(v.z>v.w)v.clip_rej|=32;
            output.push_back(v);
        }
    }
    return true;
}

void AddTriangles(const CollisionPoly* polys, unsigned count, const Vec3s* vertices, unsigned vertexCount, int bgId,
                  std::vector<proto::ColTri>& out) {
    if (!polys || !vertices) return;
    for (unsigned i=0;i<count;++i) {
        const auto& poly=polys[i];
        // Match native player collision exclusion flags.
        if (!PlayerCollisionPolygon(poly.flags_vIA)) continue;
        proto::ColTri tri{};
        unsigned material=proto::kDigStone;
        switch(func_80041F10(&gPlayState->colCtx,const_cast<CollisionPoly*>(&poly),bgId)) {
            case 0:case 3:material=proto::kDigDirt;break;
            case 1:material=proto::kDigSand;break;
            case 8:material=proto::kDigGrass;break;
            case 9:material=proto::kDigGlass;break;
            case 10:material=proto::kDigPlanks;break;
            case 12:material=proto::kDigIce;break;
            case 13:material=proto::kDigMetal;break;
        }
        tri.flags|=proto::kTriDiggable|(material<<proto::kTriMaterialShift);
        if(SurfaceType_IsHookshotSurface(&gPlayState->colCtx,const_cast<CollisionPoly*>(&poly),bgId))tri.flags|=proto::kTriHookable;
        if(std::abs(int(poly.normal.y))<23000 && (func_80041DB8(&gPlayState->colCtx,const_cast<CollisionPoly*>(&poly),bgId)&0xE))
            tri.flags|=proto::kTriClimbable;
        bool valid=true;
        for(int k=0;k<3;++k) {
            unsigned id=COLPOLY_VTX_INDEX(poly.vtxData[k]);
            if(id>=vertexCount) { valid=false;break; }
            const auto& v=vertices[id];
            Point p=ToMinecraft({double(v.x),double(v.y),double(v.z)},world);
            tri.v[k*3]=float(p.x);tri.v[k*3+1]=float(p.y);tri.v[k*3+2]=float(p.z);
        }
        if(valid) out.push_back(tri);
    }
}

void SnapshotCollision() {
    auto& col=gPlayState->colCtx;
    if (lastHeader!=col.colHeader || collisionTerrainRevision!=terrain.Revision()) {
        staticTris.clear();lastHeader=col.colHeader;
        if(lastHeader) {
            std::vector<proto::ColTri> original;
            AddTriangles(lastHeader->polyList,lastHeader->numPolygons,lastHeader->vtxList,lastHeader->numVertices,BGCHECK_SCENE,original);
            for(const auto& tri:original)terrain.Collision(tri,staticTris);
        }
        collisionTerrainRevision=terrain.Revision();
    }
}
void StreamPlatforms() {
    auto& col=gPlayState->colCtx;
    platforms.worldId=world;platforms.epoch=epoch;platforms.count=platforms.triCount=0;
    for(int i=0;i<BG_ACTOR_MAX;++i) {
        if(!(col.dyna.bgActorFlags[i]&1) || (col.dyna.bgActorFlags[i]&6)) continue;
        const auto& bg=col.dyna.bgActors[i];
        if(!bg.colHeader || !bg.actor || !bg.actor->update || blockCollision.Owns(bg.actor)) continue;
        unsigned start=bg.dynaLookup.polyStartIndex,count=bg.colHeader->numPolygons;
        if(start+count>unsigned(col.dyna.polyListMax)) continue;
        if(platforms.count>=proto::kMaxPlatforms || count>proto::kMaxPlatformTris-platforms.triCount)continue;
        auto& id=actorIds[bg.actor];if(!id)id=nextActorId++;
        auto& record=platforms.records[platforms.count];record={};record.id=id;
        record.flags=reinterpret_cast<DynaPolyActor*>(bg.actor)->transformFlags;
        record.first=platforms.triCount;
        const auto& t=bg.curTransform;MtxF matrix;
        SkinMatrix_SetTranslateRotateYXZScale(&matrix,t.scale.x,t.scale.y,t.scale.z,t.rot.x,t.rot.y,t.rot.z,t.pos.x,t.pos.y,t.pos.z);
        auto pos=ToMinecraft({t.pos.x,t.pos.y,t.pos.z},world);
        record.x=pos.x;record.y=pos.y;record.z=pos.z;record.yaw=ZeldaYawToMinecraft(t.rot.y);
        const float linear[]={matrix.xx,matrix.xy,matrix.xz,matrix.yx,matrix.yy,matrix.yz,matrix.zx,matrix.zy,matrix.zz};
        std::copy(std::begin(linear),std::end(linear),record.matrix);
        for(unsigned j=0;j<count;++j) {
            const auto& poly=bg.colHeader->polyList[j];
            if(!PlayerCollisionPolygon(poly.flags_vIA))continue;
            if((col.dyna.bgActorFlags[i]&8)&&col.dyna.polyList[start+j].normal.y<-16384)continue;
            proto::ColTri tri{};bool valid=true;
            if(SurfaceType_IsHookshotSurface(&col,&col.dyna.polyList[start+j],i))tri.flags|=proto::kTriHookable;
            if(std::abs(int(col.dyna.polyList[start+j].normal.y))<23000&&(func_80041DB8(&col,&col.dyna.polyList[start+j],i)&0xE))tri.flags|=proto::kTriClimbable;
            for(int k=0;k<3;++k) {
                unsigned v=COLPOLY_VTX_INDEX(poly.vtxData[k]);if(v>=bg.colHeader->numVertices){valid=false;break;}
                const auto& p=bg.colHeader->vtxList[v];
                tri.v[3*k]=p.x/float(UnitsPerBlock);tri.v[3*k+1]=p.y/float(UnitsPerBlock);tri.v[3*k+2]=p.z/float(UnitsPerBlock);
            }
            if(valid)platforms.triangles[platforms.triCount++]=tri;
        }
        record.count=platforms.triCount-record.first;if(record.count)++platforms.count;
    }
    Link::Get().WritePlatforms(platforms);
}

void StreamCollision(Point position) {
    RegionKey next{Region(position.x),Region(position.y),Region(position.z)};
    if (next!=center || (pendingRegion==queue.size() && ++refresh>=30)) {
        center=next;refresh=0;pendingRegion=0;queue.clear();
        SnapshotCollision();
        for(int x=-3;x<=3;++x) for(int y=-2;y<=2;++y) for(int z=-3;z<=3;++z)
            queue.push_back({center.x+x,center.y+y,center.z+z});
        std::stable_sort(queue.begin(),queue.end(),[&](const auto& a,const auto& b) {
            auto dist=[&](auto k){ return (k.x-center.x)*(k.x-center.x)+(k.y-center.y)*(k.y-center.y)+(k.z-center.z)*(k.z-center.z); };
            return dist(a)<dist(b);
        });
    }
    for(int budget=0;budget<24 && pendingRegion<queue.size();++budget) {
        auto key=queue[pendingRegion];
        auto bytes=TrianglePacket(staticTris,key,epoch);
        if(!Link::Get().WriteCollision(proto::kColTris,bytes.data(),unsigned(bytes.size()))) break;
        ++pendingRegion;
    }
}

void Water(Point p) {
    proto::WaterGrid grid{};
    grid.originX=int(std::floor(p.x))-8;grid.originZ=int(std::floor(p.z))-8;grid.worldId=world;
    std::fill(std::begin(grid.surface),std::end(grid.surface),proto::kNoWater);
    auto* header=gPlayState->colCtx.colHeader;
    if(header) for(unsigned i=0;i<header->numWaterBoxes;++i) {
        auto& b=header->waterBoxes[i];
        unsigned room=WATERBOX_ROOM(b.properties);
        if(room!=0x3F && room!=unsigned(gPlayState->roomCtx.curRoom.num)) continue;
        Point low=ToMinecraft({double(b.xMin),double(b.ySurface),double(b.zMin)},world);
        Point high=ToMinecraft({double(b.xMin+b.xLength),double(b.ySurface),double(b.zMin+b.zLength)},world);
        for(int z=0;z<16;++z) for(int x=0;x<16;++x) {
            double px=grid.originX+x+0.5,pz=grid.originZ+z+0.5;
            if(px>=low.x && px<=high.x && pz>=low.z && pz<=high.z) grid.surface[z*16+x]=float(low.y);
        }
    }
    Link::Get().WriteWaterGrid(grid);
}

bool ShowMinecraftOverlay() {
    return (MinecraftPresentation() &&
        (UsesMinecraftHud() || (mc.flags&(proto::kMcScreenOpen|proto::kMcDebugOverlay)))) ||
        (nativePlayer && (mc.flags&proto::kMcDebugOverlay));
}

class MinecraftOverlay {
public:
    MinecraftOverlay() { Hide(); }
    void Hide() { gSPEndDisplayList(commands.data()); }
    void Reset() { Hide();ready=false; }
    void Attach(PlayState* play) {
        // Zelda's pause menu draws below the overlay list: Steve's held item and hotbar would cover it.
        if(play->pauseCtx.state||play->pauseCtx.debugState) return;
        gSPDisplayList(play->state.gfxCtx->overlay.p++,commands.data());
    }
    void Present() {
        Hide();
        if(!InGame()||!ShowMinecraftOverlay()) return;
        auto fast=std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
        auto intp=fast?fast->GetInterpreterWeak().lock():nullptr;
        if(!intp) return;
        auto* api=intp->GetCurrentRenderingAPI();if(!api) return;
        if(api!=owner) { owner=api;framebuffer=api->CreateFramebuffer();ready=false; }
        auto& link=Link::Get();
        if(link.AcquireOverlayFrame()) {
            auto* h=link.FrontHeader();
            if(h->width && h->height && h->width<=proto::kMaxOverlayW && h->height<=proto::kMaxOverlayH) {
                auto* previous=intp->mRenderingState.mTextures[0];
                api->SelectTextureFb(framebuffer);
                api->SetSamplerParameters(0,false,G_TX_CLAMP,G_TX_CLAMP);
                api->UploadTexture(link.FrontPixels(),h->width,h->height);
                if(previous) api->SelectTexture(0,previous->second.texture_id);
                bottomUp=(h->flags&1)!=0;ready=true;
            }
        }
        // Minecraft screens and F3 remain above the Zelda HUD. Ordinary held
        // items/hotbar go through the native overlay list, below Interface_Draw.
        if(!ready||ForegroundLayer()) return;
        Gfx* p=Gfx_SetupDL_39(commands.data());
        gDPPipeSync(p++);
        gDPSetCycleType(p++,G_CYC_1CYCLE);
        gDPSetRenderMode(p++,G_RM_XLU_SURF,G_RM_XLU_SURF2);
        gDPSetCombineMode(p++,G_CC_DECALRGBA,G_CC_DECALRGBA);
        gDPSetTextureFilter(p++,G_TF_POINT);
        gDPSetTexturePersp(p++,G_TP_NONE);
        gDPSetTextureLUT(p++,G_TT_NONE);
        gDPSetScissor(p++,G_SC_NON_INTERLACE,0,0,320,240);
        gSPTexture(p++,0xFFFF,0xFFFF,0,G_TX_RENDERTILE,G_ON);
        // Virtual tile coordinates describe the whole image; the GPU retains
        // Minecraft's full resolution. G_SETTIMG_FB binds the uploaded texture
        // directly, so this metadata buffer is never imported as pixel data.
        gDPSetTextureImage(p++,G_IM_FMT_RGBA,G_IM_SIZ_16b,320,metadata.data());
        gDPSetTile(p++,G_IM_FMT_RGBA,G_IM_SIZ_16b,80,0,G_TX_RENDERTILE,0,G_TX_CLAMP,0,0,G_TX_CLAMP,0,0);
        gDPLoadTile(p++,G_TX_RENDERTILE,0,0,319<<2,239<<2);
        gDPSetTileSize(p++,G_TX_RENDERTILE,0,0,319<<2,239<<2);
        gDPSetTextureImageFB(p++,G_IM_FMT_RGBA,G_IM_SIZ_16b,320,framebuffer);
        const int left=OTRGetRectDimensionFromLeftEdge(0),right=OTRGetRectDimensionFromRightEdge(320);
        gSPWideTextureRectangle(p++,left*4,0,right*4,240*4,G_TX_RENDERTILE,0,bottomUp?240*32:0,
            320*1024/(right-left),bottomUp?-1024:1024);
        gDPPipeSync(p++);
        gSPEndDisplayList(p++);
    }
    void DrawForeground(ImDrawList* list,ImVec2 start,ImVec2 end) {
        if(ready&&owner&&ShowMinecraftOverlay()&&ForegroundLayer())
            list->AddImage(reinterpret_cast<ImTextureID>(owner->GetFramebufferTextureId(framebuffer)),start,end,
                bottomUp?ImVec2(0,1):ImVec2(0,0),bottomUp?ImVec2(1,0):ImVec2(1,1));
    }
private:
    bool ForegroundLayer() const { return (mc.flags&(proto::kMcScreenOpen|proto::kMcDebugOverlay))!=0; }
    std::array<Gfx,32> commands{};
    std::array<unsigned char,16> metadata{};
    Fast::GfxRenderingAPI* owner=nullptr;
    int framebuffer=0;
    bool ready=false,bottomUp=true;
} minecraftOverlay;

// Minecraft TNT goes off like an original Zelda bomb at the same spot: its blast
// collider breaks bombable rocks and walls, hurts enemies and sets off switches,
// with the original fireball, shockwave, flash, sound and camera shake. Minecraft's
// explosion has already hurt Steve, so this blast leaves Link alone.
void ZeldaBombBlast(const proto::McEvent& event) {
    if(!std::isfinite(event.a) || !std::isfinite(event.b) || !std::isfinite(event.c)) return;
    Point at=ToZelda({event.a,event.b,event.c},world);
    auto* player=GET_PLAYER(gPlayState);
    if(!player || !ValidZeldaPosition(at)) return;
    // Other scenes sit thousands of blocks away in the mirror world.
    if(std::hypot(at.x-player->actor.world.pos.x,at.z-player->actor.world.pos.z)>64*UnitsPerBlock ||
       std::abs(at.y-player->actor.world.pos.y)>32*UnitsPerBlock) return;
    // An OoT bomb's blast sphere grows by (8 + rot.z) units a frame for ten frames;
    // match it to Minecraft's radius (TNT: 4 blocks).
    float radius=std::isfinite(event.d) ? std::clamp(event.d,0.5f,16.0f) : 4.0f;
    int growth=std::clamp(int(std::lround(radius*UnitsPerBlock/10.0))-8,0,56);
    auto* bomb=reinterpret_cast<EnBom*>(Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_BOM,
        float(at.x),float(at.y),float(at.z),0,0,s16(growth),BOMB_BODY));
    if(!bomb) return;
    bomb->timer=1;
    bomb->explosionCollider.base.atFlags&=~AT_TYPE_ENEMY;
    // A fused bomb updates its blast centre while it is drawn; this one explodes
    // on its first update, so give the sphere the bomb's position now.
    bomb->explosionCollider.elements[0].dim.worldSphere.center={s16(at.x),s16(at.y),s16(at.z)};
    if(CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
        SPDLOG_INFO("SoHCraft: TNT blast at {:.0f} {:.0f} {:.0f}, radius {} blocks",at.x,at.y,at.z,radius);
}

void Frame() {
    auto& link=Link::Get();
    if(!link.Valid()) return;
    link.Heartbeat();
    autoLauncher.Tick(link.McAlive());
    TickCoopSession(link);
    bool foreground=Foreground();
    int inputFrame=ImGui::GetFrameCount();
    bool newInputFrame=inputFrame!=lastInputFrame;
    lastInputFrame=inputFrame;
    link.ReadMcState(mc);
    unsigned uiPressed=CVarGetInteger("gMods.SoHCraft.NativeUiPressed",0);
    CVarSetInteger("gMods.SoHCraft.NativeUiPressed",0);
    if(uiPressed && CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
        SPDLOG_INFO("SoHCraft native UI: window press {} foreground {} pause {}",uiPressed,foreground,InGame()?gPlayState->pauseCtx.state:0);
    TickVault();
    bool queuedSpace=CVarGetInteger("gMods.SoHCraft.VaultPressed",0)!=0;
    CVarSetInteger("gMods.SoHCraft.VaultPressed",0);
    bool rawSpace=(::GetAsyncKeyState(VK_SPACE)&0x8000)!=0;
    bool space=foreground && rawSpace;
    bool spacePress=(space&&!vaultKey)||(foreground&&!vaultKey&&(queuedSpace||
        (newInputFrame&&ImGui::IsKeyPressed(ImGuiKey_Space,false))));
    vaultJump.Release(rawSpace || spacePress);
    bool replayJump=false;
    if(spacePress) {
        SyncAttachment();
        bool accepted=TryBeginVault();
        if(accepted)vaultJump.Accept();
        else if(VaultInputReady() &&
                ((::GetAsyncKeyState(VK_LSHIFT)|::GetAsyncKeyState(VK_RSHIFT))&0x8000) &&
                VaultEligible(*GET_PLAYER(gPlayState),mc.flags&proto::kMcOnGround,true,
                    mc.flags&proto::kMcSwimming,mc.flags&proto::kMcFlying,mc.flags&proto::kMcBlocking,yaw)) {
            // Shift is forwarded later in this frame. Wait for Minecraft's actual
            // crouch state before allowing Space to start an ordinary jump.
            vaultJump.Begin(GetTickCount64());
            vaultInputWorld=world;vaultInputTeleport=teleport;vaultInputPlayer=GET_PLAYER(gPlayState);
        }
        if(InGame() && CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
            SPDLOG_INFO("SoHCraft vault input: accepted={} waiting={} driving={} scripted={} MC flags={} yaw={} ledge={} rise={} wall={}",
                        accepted,vaultJump.waiting,driving,Scripted(),mc.flags,yaw,GET_PLAYER(gPlayState)->ledgeClimbType,
                        GET_PLAYER(gPlayState)->yDistToLedge,GET_PLAYER(gPlayState)->distToInteractWall);
    }
    if(vaultJump.waiting) {
        bool valid=VaultInputReady() && world==vaultInputWorld && teleport==vaultInputTeleport &&
                   GET_PLAYER(gPlayState)==vaultInputPlayer;
        auto result=vaultJump.Tick(GetTickCount64(),valid,(mc.flags&proto::kMcSneaking)!=0);
        if(result==VaultJumpInput::Poll::Attempt) {
            SyncAttachment();
            bool accepted=TryBeginVault();
            if(accepted)vaultJump.Accept();else {vaultJump.Reject();replayJump=true;}
            if(CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
                SPDLOG_INFO("SoHCraft vault crouch acknowledgement: accepted={} MC flags={}",accepted,mc.flags);
        }else if(result==VaultJumpInput::Poll::Jump)replayJump=true;
        // A canceled request stays captured until release, with no delayed jump
        // after a scene, menu, focus or native-control change.
    }
    vaultKey=rawSpace;
    bool f8=foreground && BoundDown(proto::kKeyToggleControl);
    if((f8 && !toggledKey) || (BoundPressedThisFrame(proto::kKeyToggleControl,newInputFrame) && !toggledKey))
        CVarSetInteger(Enabled,!CVarGetInteger(Enabled,0));
    toggledKey=f8;
    if(keyBinds.Get(proto::kKeyInventory)!='J')uiPressed&=~128u;
    if(keyBinds.Get(proto::kKeyInteract)!='G')uiPressed&=~32u;
    bool interactDown=foreground && BoundDown(proto::kKeyInteract);
    if(keyBinds.Get(proto::kKeyInteract)!='G' && interactDown && !interactKey)uiPressed|=32;
    interactKey=interactDown;
    bool j=foreground && BoundDown(proto::kKeyInventory);
    if(keyBinds.Get(proto::kKeyInventory)!='J' && BoundPressedThisFrame(proto::kKeyInventory,newInputFrame))uiPressed|=128;
    if(((j&&!inventoryKey)||(uiPressed&128))&&InGame()&&CVarGetInteger(Enabled,0)&&link.McAlive()
        &&!gPlayState->transitionTrigger&&!gPlayState->csCtx.state&&(!NativeText()||gPlayState->pauseCtx.state)
        &&!Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible()&&!(mc.flags&proto::kMcScreenOpen)) {
        pausePending=true;SPDLOG_INFO("SoHCraft: native inventory toggle requested (pause={})",gPlayState->pauseCtx.state);
    }
    inventoryKey=j;
    bool uiActive=InGame()&&(gPlayState->pauseCtx.state||NativeText())&&CVarGetInteger(Enabled,0)&&foreground;
    CVarSetInteger("gMods.SoHCraft.NativeUiActive",uiActive);
    if(uiActive) {
        int horizontal=NativeUiAxis(uiPressed&1,uiPressed&2),vertical=NativeUiAxis(uiPressed&4,uiPressed&8);
        if(horizontal)pauseHorizontal=horizontal;
        if(vertical)pauseVertical=vertical;
        if(gPlayState->pauseCtx.state) {
            if(uiPressed&(16|32|64))pauseButtons|=BTN_A;
            if(uiPressed&256)pauseButtons|=BTN_CLEFT;
            if(uiPressed&512)pauseButtons|=BTN_CDOWN;
            if(uiPressed&1024)pauseButtons|=BTN_CRIGHT;
            if(uiPressed&2048)pauseButtons|=BTN_Z;
            if(uiPressed&4096)pauseButtons|=BTN_R;
        }
    }
    suspended=!CVarGetInteger(Enabled,0) || !foreground || Scripted();
    nativePlayer=InGame() && foreground && (NativeSequence() ||
        (!CVarGetInteger(Enabled,0) && !Scripted()));
    if(InGame()) {
        unsigned nextWorld=CurrentWorld();
        unsigned nextPid=link.McPid();
        if(nextWorld!=world || (nextPid && nextPid!=mcPid)) {
            if(nextPid && nextPid!=mcPid) { sharedHealth.Begin(gSaveContext.fileNum);minecraftOverlay.Reset(); }
            world=nextWorld;mcPid=nextPid;++epoch;++teleport;
            resetMeshes=true;lastHeader=nullptr;center={INT_MAX,INT_MAX,INT_MAX};queue.clear();pendingRegion=0;
            yaw=ZeldaYawToMinecraft(GET_PLAYER(gPlayState)->actor.shape.rot.y);pitch=0;
            pendingClear=true;
        }
        if(!nativePlayer && priorNativePlayer) {
            if(!vaultHandoff&&!priorEnemyMovement&&!priorItemAiming){yaw=ZeldaYawToMinecraft(GET_PLAYER(gPlayState)->actor.shape.rot.y);pitch=0;}
            vaultHandoff=false;
        }
        if(suspended!=priorSuspended || nativePlayer!=priorNativePlayer) ++teleport;
    }
    priorSuspended=suspended;
    priorNativePlayer=nativePlayer;
    priorEnemyMovement=nativePlayer && EnemyMovement();
    priorItemAiming=ItemAiming();
    if(pendingClear && link.WriteCollision(proto::kColClear,&epoch,sizeof(epoch))) pendingClear=false;
    link.ReadMcState(mc);
    // Audio input reads this snapshot, never a scene/player pointer that may be unloading.
    bool ocarina=InGame() && foreground && CVarGetInteger(Enabled,0) && link.McAlive()
        && !(mc.flags&proto::kMcScreenOpen)
        && (GET_PLAYER(gPlayState)->itemAction==PLAYER_IA_OCARINA_FAIRY || GET_PLAYER(gPlayState)->itemAction==PLAYER_IA_OCARINA_OF_TIME);
    ocarinaInputReady.store(ocarina);ocarinaSongReady.store(ocarina && gPlayState->msgCtx.msgMode==MSGMODE_OCARINA_PLAYING);
    if(!InGame() || !link.McAlive()){songTarget=ITEM_NONE;songStarted=0;}
    if(InGame()) {
        if(sharedHealth.file!=gSaveContext.fileNum) sharedHealth.Begin(gSaveContext.fileNum);
        if(link.McAlive()) gSaveContext.health=sharedHealth.Import(gSaveContext.health,gSaveContext.healthCapacity,mc);
    }
    bool nativeInput=InGame() && foreground && CVarGetInteger(Enabled,0) && link.McAlive()
        && !gPlayState->pauseCtx.state && !gPlayState->transitionTrigger
        && !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible()
        && (!(mc.flags&proto::kMcScreenOpen) || NativeText());
    bool right=(::GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
    bool carriedExplosive=nativeInput && !NativeSequence() && HeldExplosive(*GET_PLAYER(gPlayState));
    if(explosiveUseInput.Tick(right,newInputFrame&&ImGui::IsMouseClicked(ImGuiMouseButton_Right,false),carriedExplosive))actionPending=true;
    bool explosiveRight=carriedExplosive || explosiveUseInput.Capturing();
    useNativeRight=nativeInput && (explosiveRight || NativeText() || ((!NativeSequence() || Traversing()) && !(mc.flags&proto::kMcShield) && NativeActionAvailable()));
    if(!explosiveRight && !NativeText() && zeldaSelected<proto::kItemCount && ZeldaItemOwned(inventory,zeldaSelected)) useNativeRight=false;
    bool action=nativeInput && (BoundDown(proto::kKeyInteract) || (!explosiveRight && useNativeRight && right) ||
        (NativeText() && ((::GetAsyncKeyState(VK_RETURN)&0x8000)||(::GetAsyncKeyState(VK_SPACE)&0x8000)||(::GetAsyncKeyState(VK_LBUTTON)&0x8000))));
    if(nativeInput && NativeSequence() && (uiPressed&(16|32|64)))actionPending=true;
    if(nativeInput && NativeSequence() && BoundPressedThisFrame(proto::kKeyInteract,newInputFrame))actionPending=true;
    if(action && !actionDown && (NativeSequence() || useNativeRight)) actionPending=true;
    actionDown=action;actionHeld=action;
    if(newInputFrame && nativeInput && Traversing())
        traversalKeys.Capture((ImGui::IsKeyPressed(ImGuiKey_W,false)?1:0)-(ImGui::IsKeyPressed(ImGuiKey_S,false)?1:0));
    if(!nativeInput || !Traversing()) traversalKeys.Reset();
    if(nativeInput && Riding() && !NativeText())horseInput.Capture(mc.flags);else horseInput.Reset();
    if(!nativeInput) actionPending=false;
    driving=InGame() && !suspended && link.McAlive() && (mc.flags&proto::kMcInWorld) && mc.teleportAck==teleport;
    if(!driving) climbingMirror.Release(InGame() ? GET_PLAYER(gPlayState) : nullptr);
    if(previousDriving && !driving && !ItemAiming()) Release();
    if(!driving)RestoreShield();
    previousDriving=driving;
    CVarSetInteger("gMods.SoHCraft.InputCaptured",driving);
    SyncAttachment();
    if(InGame()) {
        auto* player=GET_PLAYER(gPlayState);
        Point p=ToMinecraft({player->actor.world.pos.x,player->actor.world.pos.y,player->actor.world.pos.z},world);
        // Collision is tied to Zelda's simulation, not the number of interpolated presents.
        static ULONGLONG lastCollision=0;
        auto now=::GetTickCount64();
        if(now-lastCollision>=50) { if(!pendingClear) {StreamPlatforms();StreamCollision(p);}Water(p);lastCollision=now; }
        auto window=Ship::Context::GetRawInstance()->GetWindow();
        bool mcScreen=(mc.flags&proto::kMcScreenOpen)!=0;
        if(driving || Vaulting() || (nativeInput && (ItemAiming()||EnemyMovement()||RidingView()))) {
            Ship::Context::GetRawInstance()->GetControlDeck()->BlockGameInput(InputBlocker);
            window->SetMouseCapture(!mcScreen);
            if(!mcScreen) {
                auto delta=window->GetMouseDelta();
                // Minecraft's own mouse curve and sensitivity option (MouseHandler.turnPlayer, Entity.turn).
                float s=std::isfinite(mc.sensitivity)?std::clamp(mc.sensitivity,0.0f,1.0f):0.5f;
                float f=s*0.6f+0.2f,degrees=f*f*f*8.0f*0.15f;
                yaw+=delta.x*degrees; pitch=std::clamp(pitch+delta.y*degrees,-89.9f,89.9f);
                yaw=std::remainder(yaw,360.0f);
            }
        }
        proto::SkyState sky{};
        sky.flags=proto::kSkyInGame | (((suspended && !nativePlayer) || pendingClear) ? proto::kSkyMenuOpen|proto::kSkyLoading : 0);
        if(!CVarGetInteger(Enabled,0))sky.flags|=proto::kSkyLinkControl;
        if(NativeView()) sky.flags|=proto::kSkyNativeCamera;
        if(nativePlayer) {
            sky.flags|=proto::kSkyNativePlayer;
            if(!ItemAiming()&&!RidingView())sky.flags|=proto::kSkyMenuOpen;
            if(player->stateFlags2&PLAYER_STATE2_CRAWLING) sky.flags|=proto::kSkyCrawling;
            if(Vaulting())sky.flags|=proto::kSkyVaulting;
            if(EnemyMovement())sky.flags|=proto::kSkyEnemyMovement;
            if(Riding())sky.flags|=proto::kSkyRiding;
            if(HookshotMovement())sky.flags|=proto::kSkyHookshotMovement;
        }
        if(CVarGetInteger(Enabled,0) && HeldCucco(*player))sky.flags|=proto::kSkyCucco;
        sky.worldId=world;sky.collisionEpoch=epoch;sky.teleportSeq=teleport;
        sky.posX=p.x;sky.posY=p.y;sky.posZ=p.z;
        sky.riderYaw=ZeldaYawToMinecraft(player->actor.shape.rot.y);
        sky.yaw=nativePlayer&&!ItemAiming()&&!Vaulting()&&!EnemyMovement()&&!RidingView() ? ZeldaYawToMinecraft(player->actor.shape.rot.y) : yaw;
        sky.pitch=nativePlayer&&!ItemAiming()&&!Vaulting()&&!EnemyMovement()&&!RidingView() ? 0 : pitch;
        auto fast=std::dynamic_pointer_cast<Fast::Fast3dWindow>(window);
        auto interpreter=fast ? fast->GetInterpreterWeak().lock() : nullptr;
        sky.viewportW=interpreter ? interpreter->mGameWindowViewport.width : window->GetWidth();
        sky.viewportH=interpreter ? interpreter->mGameWindowViewport.height : window->GetHeight();
        // OOT noon is 0x8000; Minecraft noon is 6000 ticks (SkyClient reads an hour).
        sky.gameHour=std::fmod(float(gSaveContext.dayTime)*24.0f/65536.0f+24.0f,24.0f);
        sharedHealth.Export(gSaveContext.health,gSaveContext.healthCapacity,sky);
        link.WriteSkyState(sky);
    } else {
        proto::SkyState sky{};sky.flags=proto::kSkyLoading;sky.teleportSeq=teleport;
        link.WriteSkyState(sky);
    }
    if((!suspended || (nativeInput && (ItemAiming()||RidingView()))) && link.McAlive()) {
        // Win32 virtual keys -> SDL scancodes expected by the Minecraft input bridge.
        static const std::pair<int,int> keys[]={
            {VK_LCONTROL,224},{VK_LSHIFT,225},{VK_LMENU,226},{VK_RCONTROL,228},{VK_RSHIFT,229},{VK_RMENU,230},
            // Modifiers and F3 precede the keys they modify, including F3+B and F3+F4.
            {VK_F3,60},{VK_F1,58},{VK_F2,59},{VK_F4,61},{VK_F5,62},{VK_F6,63},{VK_F7,64},{VK_F9,66},{VK_F12,69},
            {'A',4},{'B',5},{'C',6},{'D',7},{'E',8},{'F',9},{'G',10},{'H',11},{'I',12},{'J',13},{'K',14},{'L',15},{'M',16},
            {'N',17},{'O',18},{'P',19},{'Q',20},{'R',21},{'S',22},{'T',23},{'U',24},{'V',25},{'W',26},{'X',27},{'Y',28},{'Z',29},
            {'1',30},{'2',31},{'3',32},{'4',33},{'5',34},{'6',35},{'7',36},{'8',37},{'9',38},{'0',39},
            {VK_RETURN,40},{VK_BACK,42},{VK_TAB,43},{VK_SPACE,44},{VK_OEM_MINUS,45},{VK_OEM_PLUS,46},
            {VK_OEM_4,47},{VK_OEM_6,48},{VK_OEM_5,49},{VK_OEM_1,51},{VK_OEM_7,52},{VK_OEM_3,53},{VK_OEM_COMMA,54},{VK_OEM_PERIOD,55},{VK_OEM_2,56},
            {VK_RIGHT,79},{VK_LEFT,80},{VK_DOWN,81},{VK_UP,82}
        };
        for(auto [vk,sc]:keys) {
            // A Space edge must be evaluated for vaulting before it can reach Minecraft.
            bool down=vk==VK_SPACE ? rawSpace : (::GetAsyncKeyState(vk)&0x8000)!=0;
            if(vk==VK_SPACE && vaultJump.captured){lastKeys[vk]=false;continue;}
            if(vk==VK_SPACE && replayJump) {
                link.PushInput(proto::kInKey,sc,1);
                if(!down)link.PushInput(proto::kInKey,sc,0);
                lastKeys[vk]=down;continue;
            }
            if(vk==VK_SPACE && queuedSpace && !down) {
                link.PushInput(proto::kInKey,sc,1);link.PushInput(proto::kInKey,sc,0);lastKeys[vk]=false;continue;
            }
            ImGuiKey guiKey=ImGuiKey_None;
            if(vk>='A' && vk<='Z') guiKey=static_cast<ImGuiKey>(ImGuiKey_A+vk-'A');
            else if(vk>='0' && vk<='9') guiKey=static_cast<ImGuiKey>(ImGuiKey_0+vk-'0');
            else if(vk>=VK_F1 && vk<=VK_F12) guiKey=static_cast<ImGuiKey>(ImGuiKey_F1+vk-VK_F1);
            else if(vk==VK_RETURN) guiKey=ImGuiKey_Enter;
            else if(vk==VK_SPACE) guiKey=ImGuiKey_Space;
            // A queued press can be shorter than one native graphics frame.
            if(newInputFrame && !down && guiKey!=ImGuiKey_None && ImGui::IsKeyPressed(guiKey,false)) {
                link.PushInput(proto::kInKey,sc,1);link.PushInput(proto::kInKey,sc,0);lastKeys[vk]=false;continue;
            }
            if(down!=lastKeys[vk]) { link.PushInput(proto::kInKey,sc,down);lastKeys[vk]=down; }
        }
        for(auto [vk,button]:{std::pair{VK_LBUTTON,1},std::pair{VK_MBUTTON,2},std::pair{VK_RBUTTON,3},
                              std::pair{VK_XBUTTON1,4},std::pair{VK_XBUTTON2,5}}) {
            bool down=(::GetAsyncKeyState(vk)&0x8000)!=0;
            if(vk==VK_RBUTTON && useNativeRight) down=false;
            if(down!=lastKeys[vk]) { link.PushInput(proto::kInMouseButton,button,down);lastKeys[vk]=down; }
        }
        bool f10=BoundDown(proto::kKeyMinecraftMenu);
        if((f10 && !menuKey) || (BoundPressedThisFrame(proto::kKeyMinecraftMenu,newInputFrame) && !menuKey)) link.PushInput(proto::kInOpenMenu,0);
        menuKey=f10;
    }
    proto::McEvent event{};
    for(int budget=0;budget<128 && link.PopEvent(event);++budget) {
        if(event.type==proto::kEvNativeInventory && (nativeInput||(uiActive&&gPlayState->pauseCtx.state))
            &&!gPlayState->csCtx.state)pausePending=true;
        if(event.type==proto::kEvZeldaConsume && InGame() && link.McAlive()) {
            if(consumeSession!=inventory.session){consumeSession=inventory.session;consumeAck=0;}
            unsigned session;std::memcpy(&session,&event.b,4);
            if(session==inventory.session && event.weapon>consumeAck) {
                if(nativeInput)ConsumeZeldaShot(gSaveContext,event.formId);
                consumeAck=event.weapon;
            }
        }
        if(event.type==proto::kEvZeldaItem && InGame() && CVarGetInteger(Enabled,0) && link.McAlive()) {
            unsigned id=event.formId;
            if(id==ITEM_NONE && (event.flags&(1|16))) {
                if(event.flags&1){if(itemNeedsActivation)hookClickPending=false;zeldaSelected=ITEM_NONE;itemNeedsActivation=false;itemActionActive=false;}
                if(event.flags&16)zeldaShield=ITEM_NONE;
            }
            else if(ZeldaItemOwned(inventory,id)) {
                if(event.flags&1){if(itemNeedsActivation)hookClickPending=false;zeldaSelected=id;itemNeedsActivation=false;itemActionActive=false;}
                if(event.flags&16)zeldaShield=id;
                if((event.flags&2) && id>=ITEM_SHIELD_DEKU&&id<=ITEM_BOOTS_HOVER){zeldaSelected=id;itemNeedsActivation=false;itemActionActive=false;continue;}
                if((event.flags&2) && nativeInput && id>=ITEM_SONG_MINUET&&id<=ITEM_SONG_STORMS) {
                    unsigned ocarina=gSaveContext.inventory.items[SLOT_OCARINA];
                    if(ocarina==ITEM_OCARINA_FAIRY||ocarina==ITEM_OCARINA_TIME){songTarget=id;songStarted=0;id=ocarina;}
                }
                if((event.flags&2) && nativeInput && HeldExplosive(*GET_PLAYER(gPlayState))) {
                    // A second press releases the existing actor, even on its last ammo.
                    // Never resend its C button and accidentally equip another explosive.
                    actionPending=true;
                } else if((event.flags&(2|4)) && nativeInput && !MinecraftWeapon(id) && (id<=ITEM_BOW_ARROW_LIGHT || id>=ITEM_SWORD_KOKIRI&&id<=ITEM_BOOTS_HOVER||id==ITEM_SWORD_KNIFE)) {
                    if(ClickFiredTool(id)) {
                        auto* p=GET_PLAYER(gPlayState);
                        // A busy click is consumed, never queued for a surprise
                        // second shot after return or during a native sequence.
                        bool hookHeld=p->heldItemAction==PLAYER_IA_HOOKSHOT||p->heldItemAction==PLAYER_IA_LONGSHOT;
                        if(!(event.flags&2) || NativeSequence() || hookClickPending
                            || (hookHeld&&!p->heldActor) || (p->stateFlags1&PLAYER_STATE1_BOOMERANG_THROWN))continue;
                        if(id==ITEM_BOOMERANG) {
                            // The original EnBoom actor handles flight, collision,
                            // retrieval and return. No equip/throw animation or
                            // Player_SetParallel/target selection precedes this click.
                            if(std::find(std::begin(inventory.buttonItems),std::end(inventory.buttonItems),id)==std::end(inventory.buttonItems))continue;
                            auto* boom=reinterpret_cast<EnBoom*>(Actor_Spawn(&gPlayState->actorCtx,gPlayState,ACTOR_EN_BOOM,
                                p->actor.world.pos.x+Math_SinS(p->actor.shape.rot.y)*10,p->actor.world.pos.y+30,
                                p->actor.world.pos.z+Math_CosS(p->actor.shape.rot.y)*10,p->actor.focus.rot.x,p->actor.shape.rot.y,0,0));
                            if(boom) {
                                zeldaSelected=id;SoHCraft_ToolLaunch(&boom->actor);
                                boom->moveTo=nullptr;boom->returnTimer=20;
                                p->boomerangActor=&boom->actor;p->boomerangQuickRecall=false;
                                p->stateFlags1|=PLAYER_STATE1_BOOMERANG_THROWN;
                                Player_PlaySfx(&p->actor,NA_SE_IT_BOOMERANG_THROW);
                            }
                            continue;
                        }
                        hookClickPending=true;hookClickYaw=yaw;hookClickPitch=pitch;
                    }
                    zeldaSelected=id;itemEquipDelay=0;itemNeedsActivation=true;itemActionActive=true;
                }
            }
        }
        if(event.type==proto::kEvNativeInteract) {
            if(nativeInput) actionPending=true;
            if(InGame() && CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
                SPDLOG_INFO("SoHCraft native action: accepted={} dialogue={} native sequence={}",nativeInput,gPlayState->msgCtx.msgMode,NativeSequence());
        }
        if(event.type==proto::kEvSpinCharge) {
            if(event.flags==0)CancelSpin();
            else if(SpinEligible(event.weapon) && std::isfinite(event.a) && event.a>=0 && event.a<=1200) {
                spinWeapon=event.weapon;spinTicks=unsigned(event.a);spinUpdated=GetTickCount64();spinHeld=true;
                BeginSpin(event.weapon);
            }
        }
        if(event.type==proto::kEvZeldaSpin) {
            unsigned level=0;
            if(SpinEligible(event.weapon) && attacks.size()<128 && event.flags>=1 && event.flags<=3) {
                level=1;spinWeapon=event.weapon;BeginSpin(event.weapon);
                auto* effect=LiveSpin()?reinterpret_cast<EnMThunder*>(spinEffect):nullptr;
                if(event.flags>=2 && effect && gSaveContext.isMagicAcquired && gSaveContext.magic>=2 &&
                    (gSaveContext.magicState==MAGIC_STATE_IDLE || effect->isUsingMagic))level=event.flags;
                spinHeld=false;spinRelease=true;spinTicks=level>=3?40:level==2?20:0;
                // Charged native spins use EnMThunder's expanding, original collider.
                // The uncharged slash has no magic actor collider in the base game.
                if(level==1){event.flags=level;attacks.push_back(event);}
            } else CancelSpin();
            link.PushInput(proto::kInSpinResult,std::uint16_t(event.formId),level);
        }
        if(event.type==proto::kEvNativeVault && nativeInput)TryBeginVault();
        if(event.type==proto::kEvKeyBindings && keyBinds.Apply(event.formId,event.flags)) {
            ocarinaCancelVk.store(keyBinds.Get(proto::kKeyInteract));
            SPDLOG_INFO("SoHCraft: control {} now uses virtual key {}",event.formId,keyBinds.Get(event.formId));
        }
        if(event.type==proto::kEvExplosion && (event.flags&proto::kExplosionZeldaBomb) && InGame() && link.McAlive())
            ZeldaBombBlast(event);
        // Protocol 15 uses the acknowledged server health ledger, including death.
        if(driving && event.type==proto::kEvHitActor && attacks.size()<128) attacks.push_back(event);
        if(driving && event.type==proto::kEvZeldaImpact && attacks.size()<128) attacks.push_back(event);
    }
    if(spinEffect && (!SpinEligible(spinWeapon) || (spinHeld && GetTickCount64()-spinUpdated>600)))CancelSpin();
    if(spinEffect && !LiveSpin()){spinEffect=nullptr;spinHeld=spinRelease=false;}
    // The game display list points to a stable renderer branch. Replace its
    // meshes only between synchronous presents, rather than only on Zelda ticks.
    if(resetMeshes) { renderer.Clear();resetMeshes=false; }
    terrain.SetWorld(world);
    link.DrainRender([](unsigned t,const std::uint8_t* p,unsigned n){
        // The client can invalidate virtual support a frame before the reset packet arrives.
        // Test the whole body so feet just below a cell boundary still recover safely.
        bool inside=InGame() && t==proto::kRenTerrainReset && terrain.IntersectsBody(
            NativeFeet(),EyeHeight()*UnitsPerBlock+8,12);
        if(terrain.Message(t,p,n)) {
            pendingRegion=queue.size();refresh=30;
            if(inside)RestoreMinedFloor();
        }
        blockCollision.Message(t,p,n);renderer.Message(t,p,n);
    },4ull<<20);
    Fast::gWorldTriangleClipper=terrain.Empty()?nullptr:ClipTerrainTriangle;
    if(InGame() && link.McAlive()) renderer.Present(world,AvatarFeet(),ReplacesPlayer() && (NativeView() || mc.cameraMode!=0),gPlayState);
    else renderer.Hide();
    minecraftOverlay.Present();
    proto::InventoryState next{};
    if(InGame()) {
        next=ZeldaInventory(gSaveContext,sharedHealth.session+gSaveContext.fileNum,gSaveContext.mapIndex);
        auto branch=SaveDirectory().lexically_relative(launch::GameDirectory()).generic_string();
        auto key=InventoryProfileKey(branch,gSaveContext.fileNum,gSaveContext.ship.stats.fileCreatedAt,
            gSaveContext.ship.quest.id,IS_RANDO?Rando::Context::GetInstance()->GetSeed():0);
        std::snprintf(next.profileKey,sizeof(next.profileKey),"%s",key.c_str());
    }
    next.selectedItem=zeldaSelected;
    if(consumeSession!=next.session){consumeSession=next.session;consumeAck=0;}
    next.consumeAck=consumeAck;
    static const std::string assets=AssetDirectory();std::snprintf(next.assetDirectory,sizeof(next.assetDirectory),"%s",assets.c_str());
    next.revision=inventory.revision;
    if(std::memcmp(&next,&inventory,sizeof(next)))next.revision=++inventoryRevision;
    inventory=next;link.WriteInventory(inventory);
}

void SyncAttachment() {
    if(!ReplacesPlayer()) return;
    auto* player=GET_PLAYER(gPlayState);
    if(MinecraftPosition()) {
        SyncPlayerAttachment(*player,Feet(),yaw,EyeHeight());
        SyncExplosivePose(*player,Feet(),yaw,EyeHeight());
    }
    else SyncPlayerBodyAnchors(*player,NativeFeet(),ZeldaYawToMinecraft(player->actor.shape.rot.y),EyeHeight());
}
void ResetVault() {
    vault.Reset();vaultPlayer=nullptr;vaultClock=0;fallMotion.Reset();
}
double VaultHeight() {return LINK_IS_ADULT ? 68.0 : 44.0;}
double VaultRadius() {return 12.0*VaultHeight()/72.0;}
bool VaultBodyClear(Point feet,double height,double radius) {
    auto* player=GET_PLAYER(gPlayState);
    Vec3f pos{float(feet.x),float(feet.y+0.5),float(feet.z)},result{};
    CollisionPoly* poly=nullptr;s32 bgId=0;
    for(float sample:{1.f,float(height/2),float(height-0.5)}) {
        if(BgCheck_EntitySphVsWall4(&gPlayState->colCtx,&result,&pos,&pos,float(radius),&poly,&bgId,&player->actor,sample)
           && std::hypot(result.x-pos.x,result.z-pos.z)>0.1)return false;
    }
    float ceiling=0;
    for(auto [dx,dz]:{std::pair{0.,0.},std::pair{-radius,-radius},std::pair{-radius,radius},
                     std::pair{radius,-radius},std::pair{radius,radius}}) {
        Vec3f sample{float(feet.x+dx),float(feet.y+0.5),float(feet.z+dz)};
        if(BgCheck_EntityCheckCeiling(&gPlayState->colCtx,&ceiling,&sample,float(height+1),&poly,&bgId,&player->actor))return false;
    }
    auto& collision=gPlayState->colChkCtx;
    for(int i=0;i<collision.colOCCount;++i) {
        auto* c=collision.colOC[i];
        if(!c || !NativeSolidActor(c->actor) || !(c->ocFlags1&OC1_ON) ||
           !(c->ocFlags1&OC1_TYPE_PLAYER) || (c->ocFlags1&OC1_NO_PUSH))continue;
        bool blocked=false;
        BodyElements(c,[&](ColliderInfo& info,Point p,float r,float h) {
            if((info.ocElemFlags&OCELEM_ON) && feet.y+height>p.y+0.5 && feet.y<p.y+h-0.5 &&
               std::hypot(feet.x-p.x,feet.z-p.z)<radius+r)blocked=true;
        });
        if(blocked)return false;
    }
    return true;
}
bool VaultLandingClear(Point feet,double height,double radius) {
    // Native Link can stand on a narrow fence with his body extending past its
    // edges. Require a real floor under his feet, not under the whole cylinder.
    Vec3f sample{float(feet.x),float(feet.y+2),float(feet.z)};
    CollisionPoly* poly=nullptr;
    double ground=BgCheck_EntityRaycastFloor1(&gPlayState->colCtx,&poly,&sample);
    if(!poly || poly->normal.y<28000 || std::abs(ground-feet.y)>2.5)return false;
    return VaultBodyClear(feet,height,radius);
}
bool VaultInputReady() {
    return InGame() && driving && !Scripted() && Foreground() && CVarGetInteger(Enabled,0) &&
           Link::Get().McAlive() && mc.teleportAck==teleport &&
           !(mc.flags&(proto::kMcScreenOpen|proto::kMcDead)) && (mc.flags&proto::kMcInWorld);
}
bool TryBeginVault() {
    if(!VaultInputReady())return false;
    auto* p=GET_PLAYER(gPlayState);
    if(!VaultEligible(*p,mc.flags&proto::kMcOnGround,mc.flags&proto::kMcSneaking,
                      mc.flags&proto::kMcSwimming,mc.flags&proto::kMcFlying,mc.flags&proto::kMcBlocking,yaw))return false;
    Point from=Feet();
    double radius=VaultRadius(),height=VaultHeight();
    Point end{};NativeVault candidate;bool found=false;
    // Keep broad-ledge landings first. Five units centers a ten-unit fence;
    // ten units is the original native ledge probe's inset.
    for(double inset:{radius+4,5.,10.}) {
        if(!VaultDestination(*p,from,radius,end,inset) || !ValidZeldaPosition(end) ||
           !VaultLandingClear(end,height,radius))continue;
        candidate.Begin(from,end,yaw,pitch,world);bool clear=true;
        for(int i=0;i<=40;++i)if(!VaultBodyClear(candidate.At(i/40.0),height,radius)){clear=false;break;}
        if(clear){found=true;break;}
    }
    if(!found)return false;
    vault=candidate;vaultPlayer=p;vaultClock=GetTickCount64();vaultHandoff=false;fallMotion.Reset();
    Player_SetupAction(gPlayState,p,Player_Action_Idle,0);
    p->stateFlags1&=~(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE|PLAYER_STATE1_CLIMBING_LADDER|PLAYER_STATE1_JUMPING);
    p->actor.shape.yOffset=0;
    Release();
    SPDLOG_INFO("SoHCraft vault: started age={} rise={:.2f} from=({:.2f},{:.2f},{:.2f}) to=({:.2f},{:.2f},{:.2f})",
                gSaveContext.linkAge,end.y-from.y,from.x,from.y,from.z,end.x,end.y,end.z);
    return true;
}
void TickVault() {
    if(!vault.active)return;
    auto now=GetTickCount64();double seconds=vaultClock?(now-vaultClock)/1000.0:0;vaultClock=now;
    if(!Vaulting() || world!=vault.scene || CurrentWorld()!=vault.scene || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive() ||
       gPlayState->transitionTrigger || gPlayState->csCtx.state ||
       (GET_PLAYER(gPlayState)->stateFlags1&(PLAYER_STATE1_DEAD|PLAYER_STATE1_IN_CUTSCENE))) {
        ResetVault();return;
    }
    if(!Foreground() || gPlayState->pauseCtx.state ||
       Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible() ||
       (mc.flags&proto::kMcScreenOpen))return;
    NativeVault next=vault;next.Advance(std::min(seconds,0.05));
    if(!VaultBodyClear(next.Position(),VaultHeight(),VaultRadius())) {
        ResetVault();vaultHandoff=true;return;
    }
    vault=next;Puppet();
    if(vault.Finished()) {
        Point mcFeet=ToZelda({mc.x,mc.y,mc.z},world);
        if(mc.teleportAck==teleport && std::hypot(mcFeet.x-vault.end.x,mcFeet.z-vault.end.z)<0.5 &&
           std::abs(mcFeet.y-vault.end.y)<0.5) {
            auto* p=vaultPlayer;p->actor.bgCheckFlags|=1;p->fallDistance=0;
            p->actor.shape.rot.y=p->yaw=MinecraftYawToZelda(yaw);
            ResetVault();vaultHandoff=true;
            SPDLOG_INFO("SoHCraft vault: completed; Minecraft movement restored");
        }
    }
}
void SyncHeldStickPose() {
    if(!driving || !InGame() || Scripted())return;
    auto* player=GET_PLAYER(gPlayState);
    if(stickPlayer!=player || zeldaSelected!=ITEM_STICK || player->heldItemAction!=PLAYER_IA_DEKU_STICK)return;
    constexpr double rad=3.141592653589793/180.0;
    Point from=Feet();from.y+=EyeHeight()*UnitsPerBlock;
    double y=yaw*rad,p=pitch*rad;
    // Aiming the held tip lets Steve touch high torches and dip the flame onto
    // floor webs. Clip against real native terrain instead of reaching through it.
    Vec3f origin{float(from.x),float(from.y),float(from.z)};
    Vec3f tip{float(from.x-std::sin(y)*std::cos(p)*80),float(from.y-std::sin(p)*80),
              float(from.z+std::cos(y)*std::cos(p)*80)};
    Vec3f hit{};CollisionPoly* poly=nullptr;s32 bgId=0;
    if(BgCheck_EntityLineTest1(&gPlayState->colCtx,&origin,&tip,&hit,&poly,true,true,true,true,&bgId))tip=hit;
    player->meleeWeaponInfo[0].base=origin;
    player->meleeWeaponInfo[0].tip=tip;
}
void UpdateHeldStick() {
    if(!InGame()){stickPlayer=nullptr;return;}
    if(!driving || Scripted())return;
    auto* player=GET_PLAYER(gPlayState);
    bool selected=zeldaSelected==ITEM_STICK && ZeldaItemOwned(inventory,ITEM_STICK)
        && AMMO(ITEM_STICK)>0 && !(mc.flags&proto::kMcSwimming)
        && !(player->stateFlags1&PLAYER_STATE1_IN_WATER);
    if(!selected) {
        if(stickPlayer==player && player->heldItemAction==PLAYER_IA_DEKU_STICK) {
            player->nextModelGroup=Player_ActionToModelGroup(player,PLAYER_IA_NONE);
            Player_InitItemActionWithAnim(gPlayState,player,PLAYER_IA_NONE);
            player->heldItemId=ITEM_NONE;
        }
        stickPlayer=nullptr;return;
    }
    if(player->heldActor || (player->stateFlags1&PLAYER_STATE1_CARRYING_ACTOR))return;
    if(player->heldItemAction!=PLAYER_IA_DEKU_STICK || player->unk_85C<=0) {
        player->nextModelGroup=Player_ActionToModelGroup(player,PLAYER_IA_DEKU_STICK);
        Player_InitItemActionWithAnim(gPlayState,player,PLAYER_IA_DEKU_STICK);
        player->heldItemId=ITEM_STICK;
    }
    stickPlayer=player;
    SyncHeldStickPose();
}
void RestoreShield() {
    if(shieldPlayer && InGame() && GET_PLAYER(gPlayState)==shieldPlayer) {
        auto& ctx=gPlayState->colChkCtx;
        RemoveShieldCollider(ctx.colAC,ctx.colACCount,&shieldPlayer->shieldQuad.base);
        RemoveShieldCollider(ctx.colAT,ctx.colATCount,&shieldPlayer->shieldQuad.base);
        shieldPlayer->currentShield=originalShield;
        shieldPlayer->stateFlags1&=~PLAYER_STATE1_SHIELDING;
        shieldPlayer->shieldQuad.base.colType=originalShield==PLAYER_SHIELD_DEKU?COLTYPE_WOOD:COLTYPE_METAL;
        Collider_ResetQuadAC(gPlayState,&shieldPlayer->shieldQuad.base);
        Collider_ResetQuadAT(gPlayState,&shieldPlayer->shieldQuad.base);
    }
    shieldPlayer=nullptr;
}
bool ShieldActive() {
    return driving && InGame() && !Scripted() && Foreground() && Link::Get().McAlive() &&
        !(mc.flags&proto::kMcScreenOpen) && !useNativeRight &&
        (mc.flags&(proto::kMcShield|proto::kMcBlocking))==(proto::kMcShield|proto::kMcBlocking);
}
void UpdateShieldPose() {
    if(!ShieldActive() || shieldPlayer!=GET_PLAYER(gPlayState))return;
    auto* player=shieldPlayer;
    player->stateFlags1|=PLAYER_STATE1_SHIELDING;
    auto v=ShieldGeometry(Feet(),yaw,EyeHeight());
    player->shieldMf=ShieldReflectionMatrix(Feet(),yaw,EyeHeight());
    player->shieldQuad.base.colType=player->currentShield==PLAYER_SHIELD_DEKU?COLTYPE_WOOD:COLTYPE_METAL;
    Collider_SetQuadVertices(&player->shieldQuad,&v[0],&v[1],&v[2],&v[3]);
}
void BeforeCollision() {
    if(!InGame())return;
    SyncAttachment();
    auto* player=GET_PLAYER(gPlayState);
    if(shieldPlayer!=player)return;
    auto& ctx=gPlayState->colChkCtx;
    RemoveShieldCollider(ctx.colAC,ctx.colACCount,&player->shieldQuad.base);
    RemoveShieldCollider(ctx.colAT,ctx.colATCount,&player->shieldQuad.base);
    if(!ShieldActive()){RestoreShield();return;}
    UpdateShieldPose();
    // Zelda checks last tick's collider lists before updating actors. Publish the
    // current Minecraft guard here, once, before a body hit can consume the attack.
    if(CollisionCheck_SetAC(gPlayState,&ctx,&player->shieldQuad.base)>=0)
        std::rotate(ctx.colAC,ctx.colAC+ctx.colACCount-1,ctx.colAC+ctx.colACCount);
    CollisionCheck_SetAT(gPlayState,&ctx,&player->shieldQuad.base);
}
FootstepCadence footsteps;
// Link's stepping sound for the ground under Steve (grass, stone, wood, sand, shallow water, iron boots),
// one per Minecraft stride. Minecraft plays its own steps on placed blocks.
void Footsteps(PlayState* play,Player* player) {
    bool counts=driving && !Scripted() && !Riding()
        && !(mc.flags&(proto::kMcSwimming|proto::kMcFlying|proto::kMcClimbing|proto::kMcDead));
    s32 floorId=player->actor.floorBgId;
    bool placedBlock=floorId!=BGCHECK_SCENE && floorId>=0 && floorId<BG_ACTOR_MAX
        && blockCollision.Owns(play->colCtx.dyna.bgActors[floorId].actor);
    bool ground=(mc.flags&proto::kMcOnGround) && player->actor.floorPoly && !placedBlock;
    if(footsteps.Tick(mc.curX,mc.curZ,ground,counts))
        Player_PlaySteppingSfx(player,FootstepSpeed(mc.flags&proto::kMcSprinting,mc.flags&proto::kMcSneaking));
}
void BeforePlayer() {
    if(LiveSpin()) {auto* p=GET_PLAYER(gPlayState);p->stateFlags1&=~PLAYER_STATE1_CHARGING_SPIN_ATTACK;p->stateFlags2&=~PLAYER_STATE2_SPIN_ATTACKING;}
    if(driving && InGame() && !Scripted()) enemyAwareness.Sample(Feet(),mc.flags);
    else enemyAwareness.Reset();
    if(!driving || !InGame() || Scripted()) fallMotion.Reset();
    else {
        if(motionTeleport!=teleport) {motionTeleport=teleport;fallMotion.Reset();}
        Point feet=PhysicsFeet();
        fallMotion.Tick(feet.y,(mc.flags&proto::kMcOnGround)!=0,
            (mc.flags&(proto::kMcClimbing|proto::kMcSwimming|proto::kMcFlying|proto::kMcInWater))!=0 || NativeWaterContact(feet) || HeldCucco(*GET_PLAYER(gPlayState))
            || MinecraftHoverSupport(*GET_PLAYER(gPlayState),mc.flags));
    }
    if(InGame()) Footsteps(gPlayState,GET_PLAYER(gPlayState));
    else footsteps.Reset();
    Puppet();
    BeginUnderwaterPickup();
    UpdateHeldStick();
}
void ApplyPlayerInput(Input* input) {
    if(!input || !InGame() || !Foreground() || !CVarGetInteger(Enabled,0)
        || !Link::Get().McAlive() || (mc.flags&proto::kMcScreenOpen)
        || gPlayState->pauseCtx.state || gPlayState->transitionTrigger
        || Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible()) {
        grabLatch.Reset();traversalKeys.Reset();RestoreShield();itemNeedsActivation=false;hookClickPending=false;toolLockDown=false;return;
    }
    auto* player=GET_PLAYER(gPlayState);
    // Steve can sink without Minecraft's sprint-swimming pose or holding G.
    // Keep the native dive's pickup handler active only near this real item.
    if(UnderwaterPickup())input->cur.button|=BTN_A;
    if(!Riding() && !MinecraftWeapon(zeldaSelected) && zeldaSelected<proto::kItemCount && ZeldaItemOwned(inventory,zeldaSelected) && itemActionActive) {
        unsigned id=zeldaSelected;
        unsigned button=0;const unsigned buttons[]={BTN_B,BTN_CLEFT,BTN_CDOWN,BTN_CRIGHT};
        for(int i=0;i<4;i++)if(gSaveContext.equips.buttonItems[i]==ZeldaUsableItem(id)){button=buttons[i];break;}
        if(!button){itemNeedsActivation=false;itemActionActive=false;hookClickPending=false;}
        bool activeTool=id==ITEM_STICK||id>=ITEM_SWORD_KOKIRI&&id<=ITEM_SWORD_BGS||id==ITEM_SWORD_KNIFE||id==ITEM_BOW||id==ITEM_SLINGSHOT||id==ITEM_HOOKSHOT||id==ITEM_LONGSHOT||id==ITEM_BOOMERANG||id>=ITEM_BOW_ARROW_FIRE&&id<=ITEM_BOW_ARROW_LIGHT||id==ITEM_ARROW_FIRE||id==ITEM_ARROW_ICE||id==ITEM_ARROW_LIGHT||id==ITEM_HAMMER;
        if(itemNeedsActivation && ClickFiredTool(id)) {
            bool changing=(player->stateFlags1&PLAYER_STATE1_START_CHANGING_HELD_ITEM)
                || player->upperActionFunc==Player_UpperAction_ChangeHeldItem;
            if(!changing && Player_ItemToItemAction(ZeldaUsableItem(id))==player->heldItemAction
                && player->heldActor && player->heldActor->id==ACTOR_ARMS_HOOK
                && player->heldActor->parent==&player->actor) {
                // Release the original hook actor directly. Entering Zelda's
                // first-person aiming action here can strand Steve after catch.
                if(func_808350A4(gPlayState,player)) {
                    itemNeedsActivation=false;itemActionActive=false;
                }
            } else if(!changing && itemEquipDelay%5==0
                && Player_ItemToItemAction(ZeldaUsableItem(id))!=player->heldItemAction) {
                if(player->stateFlags1&PLAYER_STATE1_IN_WATER)Player_UseItem(gPlayState,player,ZeldaUsableItem(id));
                else {input->press.button|=button;input->cur.button|=button;}
            }
            if(++itemEquipDelay>60){itemNeedsActivation=false;itemActionActive=false;hookClickPending=false;}
        } else if(itemNeedsActivation) {
            if(itemEquipDelay==0){
                bool ready=activeTool && Player_ItemToItemAction(ZeldaUsableItem(id))==player->heldItemAction && !(player->stateFlags1&PLAYER_STATE1_START_CHANGING_HELD_ITEM);
                input->press.button|=button;input->cur.button|=button;itemEquipDelay=1;
                if(!activeTool || ready)itemNeedsActivation=false;
            }
            else if(Player_ItemToItemAction(ZeldaUsableItem(id))==player->heldItemAction && !(player->stateFlags1&PLAYER_STATE1_START_CHANGING_HELD_ITEM)) {
                input->press.button|=button;input->cur.button|=button;itemNeedsActivation=false;
            } else {
                ++itemEquipDelay;
                // A click can arrive during the native arrival/catch cooldown.
                // Retry the equip press until the original item change starts;
                // never repeat a use once that item is actually ready.
                if(NativeProjectileTool(id) && itemEquipDelay%5==0
                    && !(player->stateFlags1&PLAYER_STATE1_START_CHANGING_HELD_ITEM)) {
                    input->press.button|=button;input->cur.button|=button;
                }
                if(itemEquipDelay>60)itemNeedsActivation=false;
            }
        }
        bool melee=id==ITEM_STICK||id==ITEM_HAMMER||id>=ITEM_SWORD_KOKIRI&&id<=ITEM_SWORD_BGS||id==ITEM_SWORD_KNIFE;
        if(itemActionActive && activeTool && !ClickFiredTool(id) && ((::GetAsyncKeyState(melee?VK_LBUTTON:VK_RBUTTON)&0x8000) || (NativeProjectileTool(id)&&(mc.flags&proto::kMcZeldaUse))))input->cur.button|=button;
        if(itemActionActive){player->actor.focus.rot.y=MinecraftYawToZelda(yaw);player->actor.focus.rot.x=s16(-pitch*65536.0f/360.0f);}
    }
    if(itemActionActive&&!itemNeedsActivation&&!ItemSequence()&&!(mc.flags&proto::kMcZeldaUse)
       &&!(::GetAsyncKeyState(VK_RBUTTON)&0x8000))itemActionActive=false;
    toolLockDown=false;
    bool grabbing=(player->stateFlags2&(PLAYER_STATE2_GRABBING_DYNAPOLY|PLAYER_STATE2_MOVING_DYNAPOLY))!=0;
    bool grabbed=grabLatch.Tick(grabbing,actionPending);
    if(grabbing) actionPending=false;
    // G also advances native text. Do not overwrite disabled/cinematic input,
    // and let the native dialogue cooldown consume the press before injecting.
    if(!NativeText() && !(player->stateFlags1&(PLAYER_STATE1_INPUT_DISABLED|PLAYER_STATE1_IN_CUTSCENE))
        && !player->textboxBtnCooldownTimer) {
        if(actionPending) {input->cur.button|=BTN_A;input->press.button|=BTN_A;actionPending=false;}
        if((!grabbing && actionHeld) || grabbed) input->cur.button|=BTN_A;
    }
    if(HookshotMovement() && !NativeHookPull(*player)) {
        auto stick=NativeTraversalStick(false,player->actor.shape.rot.y,
            Camera_GetInputDirYaw(GET_ACTIVE_CAM(gPlayState)),1,CVarGetInteger("gEnhancements.MirroredWorld",0));
        input->cur.stick_x=input->rel.stick_x=stick.x;input->cur.stick_y=input->rel.stick_y=stick.y;
    }
    if(Traversing()) {
        int direction=((::GetAsyncKeyState('W')&0x8000)?1:0)-((::GetAsyncKeyState('S')&0x8000)?1:0);
        direction=traversalKeys.Consume(direction);
        auto stick=NativeTraversalStick((player->stateFlags2&PLAYER_STATE2_CRAWLING)!=0,player->actor.shape.rot.y,
            Camera_GetInputDirYaw(GET_ACTIVE_CAM(gPlayState)),direction,CVarGetInteger("gEnhancements.MirroredWorld",0));
        input->cur.stick_x=input->rel.stick_x=stick.x;
        input->cur.stick_y=input->rel.stick_y=stick.y;
    }
    bool shielding=ShieldActive();
    if(shielding) {
        if(shieldPlayer!=player) {
            RestoreShield();shieldPlayer=player;originalShield=player->currentShield;
        }
        // The Minecraft shield uses the native metal-shield response without
        // changing or burning any shield in Link's persistent inventory.
        bool originalShieldItem=(zeldaShield>=ITEM_SHIELD_DEKU&&zeldaShield<=ITEM_SHIELD_MIRROR&&ZeldaItemOwned(inventory,zeldaShield))
            || (zeldaSelected>=ITEM_SHIELD_DEKU&&zeldaSelected<=ITEM_SHIELD_MIRROR);
        player->currentShield=originalShieldItem?SHIELD_EQUIP_TO_PLAYER(CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD)):PLAYER_SHIELD_HYLIAN;
        // Minecraft owns windup, cooldown and item eligibility. Do not ask
        // Link's unrelated upper-body animation to decide whether this guard exists.
    } else RestoreShield();
}
void ApplyDialogueInput(PlayState* play) {
    if(play && InGame() && Foreground() && CVarGetInteger(Enabled,0) && Link::Get().McAlive()) {
        auto& input=play->state.input[0];
        if(RidingView() && !play->pauseCtx.state && !(mc.flags&proto::kMcScreenOpen)
            && !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible()) {
            horseInput.Apply(input,mc.flags,actionPending,CVarGetInteger("gEnhancements.MirroredWorld",0));
        }
        if(pausePending){input.cur.button|=BTN_START;input.press.button|=BTN_START;pausePending=false;}
        if(play->pauseCtx.state) {
            bool right=(::GetAsyncKeyState(VK_RIGHT)&0x8000)||(::GetAsyncKeyState('D')&0x8000);
            bool left=(::GetAsyncKeyState(VK_LEFT)&0x8000)||(::GetAsyncKeyState('A')&0x8000);
            bool up=(::GetAsyncKeyState(VK_UP)&0x8000)||(::GetAsyncKeyState('W')&0x8000);
            bool down=(::GetAsyncKeyState(VK_DOWN)&0x8000)||(::GetAsyncKeyState('S')&0x8000);
            if(pauseHorizontal||right||left)input.cur.stick_x=input.rel.stick_x=(right||left)?NativeUiAxis(right,left):pauseHorizontal;
            if(pauseVertical||up||down)input.cur.stick_y=input.rel.stick_y=(up||down)?NativeUiAxis(up,down):pauseVertical;
            if((pauseHorizontal||pauseVertical||pauseButtons) && CVarGetInteger("gMods.SoHCraft.Diagnostics",0))
                SPDLOG_INFO("SoHCraft native UI: injected pause axes {},{} buttons {}",input.rel.stick_x,input.rel.stick_y,pauseButtons);
            input.press.button|=pauseButtons;input.cur.button|=pauseButtons;pauseButtons=0;pauseHorizontal=pauseVertical=0;
            for(auto [key,button]:{std::pair{int('1'),int(BTN_CLEFT)},{int('2'),int(BTN_CDOWN)},{int('3'),int(BTN_CRIGHT)},{int('Q'),int(BTN_Z)},{int('E'),int(BTN_R)},{int(VK_RETURN),int(BTN_A)}}) {
                bool down=(::GetAsyncKeyState(key)&0x8000)!=0;
                if(down){input.cur.button|=button;if(!pauseKeys[key])input.press.button|=button;}
                pauseKeys[key]=down;
            }
            return;
        }
        std::fill(std::begin(pauseKeys),std::end(pauseKeys),false);
        pauseButtons=0;
        if(!NativeText())pauseHorizontal=pauseVertical=0;
    }
    if(!play || !InGame() || !NativeText() || !Foreground() || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive()) return;
    if(NativeTextAcceptsInput(play->msgCtx)) {
        if(actionPending) {
            play->state.input[0].cur.button|=BTN_A;
            play->state.input[0].press.button|=BTN_A;
            if(play->msgCtx.msgMode==MSGMODE_TEXT_DISPLAYING && !play->msgCtx.textUnskippable) {
                play->state.input[0].cur.button|=BTN_B;
                play->state.input[0].press.button|=BTN_B;
            }
            actionPending=false;
            if(CVarGetInteger("gMods.SoHCraft.Diagnostics",0)) SPDLOG_INFO("SoHCraft dialogue: injected A in mode {}",play->msgCtx.msgMode);
        }
        bool up=(::GetAsyncKeyState(VK_UP)&0x8000)||(::GetAsyncKeyState('W')&0x8000);
        bool down=(::GetAsyncKeyState(VK_DOWN)&0x8000)||(::GetAsyncKeyState('S')&0x8000);
        if(pauseVertical||up||down)play->state.input[0].rel.stick_y=(up||down)?NativeUiAxis(up,down):pauseVertical;
        pauseHorizontal=pauseVertical=0;
    }
}
void SyncFloorContact(PlayState* play,Player* player) {
    if(!driving || !InGame() || play!=gPlayState || player!=GET_PLAYER(play) || Scripted()) return;
    auto& actor=player->actor;
    // Minecraft identifies its actual support. Native animation/movement can leave
    // cached floor data at a previous height; re-query that moving surface from Steve's feet.
    if((mc.flags&proto::kMcOnGround) && mc.platformId) {
        for(int i=0;i<BG_ACTOR_MAX;i++) {
            auto& dyna=play->colCtx.dyna;auto& bg=dyna.bgActors[i];auto found=actorIds.find(bg.actor);
            if(!(dyna.bgActorFlags[i]&1) || (dyna.bgActorFlags[i]&6) || found==actorIds.end() || found->second!=mc.platformId)continue;
            Point feet=PhysicsFeet();float tolerance=std::min(64.0f,11.0f+2*std::abs(bg.curTransform.pos.y-bg.prevTransform.pos.y));
            Vec3f probe{float(feet.x),float(feet.y)+tolerance+1,float(feet.z)};
            CollisionPoly* floor=nullptr;s32 floorId=BGCHECK_SCENE;
            float height=BgCheck_EntityRaycastFloor5(play,&play->colCtx,&floor,&floorId,&actor,&probe);
            if(floor && floorId==i && floor->normal.y>0 && std::abs(feet.y-height)<=tolerance) {
                actor.floorPoly=floor;actor.floorHeight=height;actor.floorBgId=i;
                if(!(actor.bgCheckFlags&1))actor.bgCheckFlags|=2;
                actor.bgCheckFlags|=1;func_80043334(&play->colCtx,&actor,i);
                DynaPoly_SetPlayerOnTop(&play->colCtx,i);DynaPoly_SetPlayerAbove(&play->colCtx,i);return;
            }
            break;
        }
    }
    // The native query only establishes new support at/below its exact plane.
    // Minecraft contacts can rest a fraction above a moving triangle. Retain
    // Zelda's eleven-unit support tolerance, with a real queried floor required.
    Point feet=PhysicsFeet();
    if(mc.flags&proto::kMcOnGround) {
        Vec3f probe{float(feet.x),float(feet.y)+12,float(feet.z)};
        CollisionPoly* floor=nullptr;s32 floorId=BGCHECK_SCENE;
        float height=BgCheck_EntityRaycastFloor5(play,&play->colCtx,&floor,&floorId,&actor,&probe);
        if(floor && floor->normal.y>0 && std::abs(feet.y-height)<=11) {
            actor.floorPoly=floor;actor.floorHeight=height;actor.floorBgId=floorId;
            if(floorId!=BGCHECK_SCENE) {
                func_80043334(&play->colCtx,&actor,floorId);
                DynaPoly_SetPlayerOnTop(&play->colCtx,floorId);DynaPoly_SetPlayerAbove(&play->colCtx,floorId);
            }
        }
    }
    bool contact=(mc.flags&proto::kMcOnGround) && actor.floorPoly
        && actor.floorPoly->normal.y>0 && std::abs(feet.y-actor.floorHeight)<=11.0;
    if(contact) {
        if(!(actor.bgCheckFlags&1)) actor.bgCheckFlags|=2;
        actor.bgCheckFlags|=1;
    } else actor.bgCheckFlags&=~1;
}
void PlayerUpdated() {
    TickHookRecovery();
    Puppet();
    if(InGame())SyncFloorContact(gPlayState,GET_PLAYER(gPlayState));
    SyncHeldStickPose();
    if(driving && InGame())SyncExplosivePose(*GET_PLAYER(gPlayState),Feet(),yaw,EyeHeight());
    if(driving && InGame() && !Scripted() && fallMotion.landed) {
        // Use Zelda's floor exceptions, half/full-heart thresholds, multipliers,
        // defence and effects once. Minecraft fall damage is suppressed by the mod.
        if(!SoftLanding(GET_PLAYER(gPlayState))) {
            applyingLanding=true;
            func_80843E64(gPlayState,GET_PLAYER(gPlayState));
            applyingLanding=false;
        }
        // Retain the impact for BgYdanSp's original break/bounce threshold next
        // tick. Clearing it before that actor updates prevents the main web breaking.
        fallMotion.landed=false;
    }
    UpdateShieldPose();
}
void Puppet() {
    climbingMirror.Release(InGame() ? GET_PLAYER(gPlayState) : nullptr);
    if(Vaulting()) {
        auto* player=vaultPlayer;
        SyncPlayerAttachment(*player,vault.Position(),vault.yaw,EyeHeight());
        player->actor.velocity={0,0,0};player->actor.speedXZ=player->linearVelocity=0;
        player->fallDistance=0;return;
    }
    if(!InGame() || Scripted()) return;
    if(!driving) {SyncAttachment();return;}
    auto* player=GET_PLAYER(gPlayState);
    // Recover a stale native ledge pose when switching back to Minecraft control.
    if(player->stateFlags1&(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE|PLAYER_STATE1_CLIMBING_LADDER)) {
        Player_SetupAction(gPlayState,player,Player_Action_Idle,0);
        player->stateFlags1&=~(PLAYER_STATE1_HANGING_OFF_LEDGE|PLAYER_STATE1_CLIMBING_LEDGE|PLAYER_STATE1_CLIMBING_LADDER);
        player->actor.shape.yOffset=0;
    }
    if(!SyncPlayerAttachment(*player,Feet(),yaw,EyeHeight())) return;
    climbingMirror.Apply(*player,(mc.flags&proto::kMcClimbing)!=0);
    enemyAwareness.Apply(*player,mc.flags|(UnderwaterPickup()?proto::kMcSwimming:0));
    player->actor.velocity={0,0,0};player->actor.speedXZ=0;
    player->fallDistance=static_cast<s16>(std::clamp(fallMotion.distance,0.0,32767.0));
    player->fallStartHeight=static_cast<s16>(std::clamp(double(player->actor.world.pos.y)+player->fallDistance,-32768.0,32767.0));

}
void Camera() {
    if(!MinecraftPresentation() || NativeView())return;
    Point eye=AvatarFeet();
    eye.y+=EyeHeight()*proto::kUnitsPerBlock;
    if(!ValidZeldaPosition(eye)) return;
    constexpr double rad=3.141592653589793/180;
    double y=yaw*rad,p=pitch*rad;
    Point direction{-std::sin(y)*std::cos(p),-std::sin(p),std::cos(y)*std::cos(p)};
    if(mc.cameraMode==1 || mc.cameraMode==2) {
        double distance=std::clamp(double(mc.cameraDistance),0.0,8.0)*proto::kUnitsPerBlock;
        double sign=mc.cameraMode==1 ? -1 : 1;
        eye.x+=sign*direction.x*distance;eye.y+=sign*direction.y*distance;eye.z+=sign*direction.z*distance;
        if(mc.cameraMode==2) {direction.x=-direction.x;direction.y=-direction.y;direction.z=-direction.z;}
    }
    auto& view=gPlayState->view;
    view.eye={float(eye.x),float(eye.y),float(eye.z)};
    view.lookAt={float(eye.x+direction.x*100),float(eye.y+direction.y*100),float(eye.z+direction.z*100)};
    view.up={0,1,0};view.fovy=std::clamp(mc.fovDeg,30.0f,120.0f);view.zNear=2.0f;
}

void InitializeImageCamera() {
    if(!InGame() || Scripted() || !NeedsImageCameraInitialization(gPlayState)
        || CVarGetInteger("gEnhancements.DisableFixedCamera",0)) return;
    // Debug warps start with camera ID FF. Recover the real image-room camera
    // from the floor or scene spawn instead of leaving an uninitialized free view.
    auto* player=GET_PLAYER(gPlayState);auto* header=gPlayState->colCtx.colHeader;
    if(!header || !header->cameraDataList) return;
    Vec3f probe=player->actor.world.pos;probe.y+=Player_GetHeight(player);
    CollisionPoly* floor=nullptr;s32 bgId=BGCHECK_SCENE;
    int floorIndex=-1;
    if(BgCheck_EntityRaycastFloor5(gPlayState,&gPlayState->colCtx,&floor,&bgId,&player->actor,&probe)!=BGCHECK_Y_MIN
        && floor && bgId==BGCHECK_SCENE) floorIndex=SurfaceType_GetCamDataIndex(&gPlayState->colCtx,floor,bgId);
    // CAM_SET_NONE floor regions inherit the previous view. A debug warp has no
    // previous view, so use the camera requested by the original scene spawn.
    int spawnIndex=gPlayState->linkActorEntry ? (gPlayState->linkActorEntry->params&0xFF) : -1;
    int index=InitialImageCameraIndex(header,floorIndex,spawnIndex);
    if(index<0) return;
    auto* camera=GET_ACTIVE_CAM(gPlayState);
    camera->unk_14A&=~0x40;
    Camera_ChangeDataIdx(camera,index);
    if(camera->camDataIdx>=0) {
        Camera_Update(camera);
        SPDLOG_INFO("SoHCraft: initialized image-room camera {} from camera data {}",camera->setting,index);
    }
}

void AttachmentDiagnostics() {
    if(!ReplacesPlayer() || !CVarGetInteger("gMods.SoHCraft.Diagnostics",0)) return;
    static ULONGLONG last=0;auto now=::GetTickCount64();if(now-last<500) return;last=now;
    auto* p=GET_PLAYER(gPlayState);const auto& pos=p->actor.world.pos;
    const auto& head=p->bodyPartsPos[PLAYER_BODYPART_HAT];const auto& left=p->actor.shape.feetPos[FOOT_LEFT];
    const auto& right=p->actor.shape.feetPos[FOOT_RIGHT];
    SPDLOG_INFO("SoHCraft attachment: Link=({:.2f},{:.2f},{:.2f}) hat=({:.2f},{:.2f},{:.2f}) feet=({:.2f},{:.2f})/({:.2f},{:.2f})",
                pos.x,pos.y,pos.z,head.x,head.y,head.z,left.x,left.z,right.x,right.z);
    if(auto* n=p->naviActor) SPDLOG_INFO("SoHCraft attachment: Navi=({:.2f},{:.2f},{:.2f}) head distance={:.2f}",
        n->world.pos.x,n->world.pos.y,n->world.pos.z,Math_Vec3f_DistXYZ(&n->world.pos,&p->bodyPartsPos[PLAYER_BODYPART_HAT]));
    if(UsesNativeCamera(gPlayState)) {
        auto* camera=GET_ACTIVE_CAM(gPlayState);const auto& eye=gPlayState->view.eye;
        SPDLOG_INFO("SoHCraft fixed camera: setting={} native eye=({:.2f},{:.2f},{:.2f}) view eye=({:.2f},{:.2f},{:.2f}) avatar={} Minecraft control={}",
            camera->setting,camera->eye.x,camera->eye.y,camera->eye.z,eye.x,eye.y,eye.z,renderer.HasAvatar(),driving);
    }
}

class Overlay final : public Ship::GuiWindow {
public:
    Overlay():GuiWindow("",true,"SoHCraft") {}
    void InitElement() override {}
    void UpdateElement() override {}
    void DrawElement() override {}
    void Draw() override {
        if(!InGame()) return;
        auto fast=std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
        if(!fast) return;
        auto intp=fast->GetInterpreterWeak().lock();if(!intp) return;
        auto& rect=intp->mGameWindowViewport;
        ImVec2 start{float(rect.x)+ImGui::GetMainViewport()->Pos.x,float(rect.y)+ImGui::GetMainViewport()->Pos.y};
        ImVec2 end{start.x+rect.width,start.y+rect.height};
        auto& link=Link::Get();
        auto* list=ImGui::GetForegroundDrawList();
        minecraftOverlay.DrawForeground(list,start,end);
        const char* status = driving && UsesNativeCamera(gPlayState) ? "SoHCraft | Fixed Zelda camera | Minecraft control | F8: Zelda control | G: Zelda interact | E: inventory" :
            nativePlayer && RidingView() ? "SoHCraft | Epona | WASD: ride | Space: spur | G: action / dismount when stopped | F5: camera" :
            driving ? "SoHCraft experimental | F8: Zelda control | Esc: SoH menu | F3: debug | F10: Minecraft menu | F5: camera | G: Zelda interact" :
            nativePlayer && ReplacesPlayer() ? "SoHCraft | Fixed Zelda camera | Minecraft character | Zelda control | F8: Minecraft control" :
            !Link::Get().McAlive() ? autoLauncher.Status() :
            !CVarGetInteger(Enabled,0) ? "SoHCraft | Minecraft connected | F8: enable Minecraft control" :
            Scripted() ? "SoHCraft | Suspended during Zelda menus, dialogue, or cutscenes" :
            "SoHCraft | Waiting for Minecraft world and terrain... | F8: cancel";
        list->AddText({start.x+10,start.y+10},IM_COL32(255,255,255,255),status);
        if(driving && (mc.flags&proto::kMcScreenOpen)) {
            POINT point;::GetCursorPos(&point);::ScreenToClient(::GetForegroundWindow(),&point);
            link.PushInput(proto::kInCursor,0,point.x-rect.x,point.y-rect.y);
            for(ImWchar ch:ImGui::GetIO().InputQueueCharacters) link.PushInput(proto::kInText,0,ch);
        }
        if(driving && ImGui::GetIO().MouseWheel!=0) link.PushInput(proto::kInScroll,0,int(ImGui::GetIO().MouseWheel*120));
    }
};

void Register() {
    if(!Link::Get().Create()) { SPDLOG_ERROR("SoHCraft: shared memory could not be created (another host may be running)");return; }
    teleport=static_cast<unsigned>(::GetTickCount64());
    sharedHealth.session=teleport;
    autoLauncher.Begin();
    if(AutoTest::IsEnabled()) autoLauncher.Disable("Automatic Minecraft launch disabled in test mode");
    CVarSetInteger("gMods.SoHCraft.InputCaptured",0);
    CVarSetInteger("gMods.SoHCraft.VaultPressed",0);
    CVarSetInteger("gMods.SoHCraft.NativeUiPressed",0);
    CVarSetInteger("gMods.SoHCraft.NativeUiActive",0);
    auto* gi=GameInteractor::Instance;
    gi->RegisterGameHookForID<GameInteractor::OnVanillaBehavior>(VB_RECIEVE_FALL_DAMAGE,
        [](GIVanillaBehavior,bool* should,va_list) {if(driving && !applyingLanding) *should=false;});
    gi->RegisterGameHookForID<GameInteractor::OnVanillaBehavior>(VB_USE_HELD_ITEM_AFTER_CHANGE,
        [](GIVanillaBehavior,bool* should,va_list) {
            if(CVarGetInteger(Enabled,0) && Link::Get().McAlive() && ClickFiredTool(zeldaSelected)
                && itemNeedsActivation)*should=false;
        });
    gi->RegisterGameHook<GameInteractor::OnPlayerUpdate>(PlayerUpdated);
    gi->RegisterGameHook<GameInteractor::OnPlayerFirstPersonControl>([](Player* p){if(ItemAiming()){p->actor.focus.rot.y=MinecraftYawToZelda(yaw);p->actor.focus.rot.x=s16(-pitch*65536.0f/360.0f);p->actor.shape.rot.y=p->actor.focus.rot.y;}});
    gi->RegisterGameHook<GameInteractor::OnPlayDrawBegin>([](){skyMatrices.Clear();InitializeImageCamera();SyncAttachment();Camera();AttachmentDiagnostics();});
    gi->RegisterGameHook<GameInteractor::OnPlayDrawEnd>([](){
        UpdateShieldPose();
        if(InGame()) renderer.Attach(gPlayState);
    });
    gi->RegisterGameHook<GameInteractor::OnSceneInit>([](int16_t){hookRecovery.Reset();hookRecoveryPlayer=nullptr;hookClickPending=false;itemNeedsActivation=false;itemActionActive=false;climbingMirror.Release(nullptr);ResetVault();world=~0u;driving=false;nativePlayer=false;Release();blockCollision.ResetPackets();minecraftOverlay.Reset();});
    gi->RegisterGameHook<GameInteractor::OnPlayDestroy>([](){hookRecovery.Reset();hookRecoveryPlayer=nullptr;hookClickPending=false;itemNeedsActivation=false;itemActionActive=false;climbingMirror.Release(nullptr);ResetVault();world=~0u;driving=false;nativePlayer=false;Release();renderer.Clear();skyMatrices.Clear();blockCollision.Clear(gPlayState);minecraftOverlay.Reset();});
    gi->RegisterGameHook<GameInteractor::OnActorDestroy>([](void* actor){actorIds.erase(static_cast<Actor*>(actor));});
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->AddGuiWindow(std::make_shared<Overlay>());
    SPDLOG_INFO("SoHCraft 0.3.5 Minecraft bridge with ShipwrightOnline co-op ready");
}
static RegisterShipInitFunc init(Register);
}
}
extern "C" void SoHCraft_Present(void) { sohcraft::Frame(); }
extern "C" int SoHCraft_IsDriving(void) { return (sohcraft::driving && !sohcraft::EnemyMovement() && !sohcraft::HookshotMovement()) || sohcraft::Vaulting(); }
extern "C" int SoHCraft_MarketReDeadFreeze(void) {
    using namespace sohcraft;
    // The original Market actors suppress screams. Only opt Steve into the
    // native scream when the saved Minecraft setting explicitly enables it.
    return InGame() && gPlayState->sceneNum==SCENE_MARKET_RUINS
        && CVarGetInteger(Enabled,0) && Link::Get().McAlive()
        && (mc.flags&proto::kMcInWorld) && (mc.flags&proto::kMcMarketReDeadFreeze)
        && (driving || (nativePlayer && EnemyMovement()));
}
extern "C" int SoHCraft_ReplacesPlayer(void) { return sohcraft::ReplacesPlayer(); }
extern "C" int SoHCraft_UsesMinecraftHud(void) { return sohcraft::UsesMinecraftHud(); }
extern "C" void SoHCraft_DrawMinecraftOverlay(void* play) { sohcraft::minecraftOverlay.Attach(static_cast<PlayState*>(play)); }
extern "C" int SoHCraft_HasReflectingShield(void) {
    return sohcraft::driving && sohcraft::shieldPlayer && sohcraft::InGame()
        && sohcraft::shieldPlayer==GET_PLAYER(gPlayState) && (sohcraft::mc.flags&sohcraft::proto::kMcShield);
}
extern "C" int SoHCraft_OwnsShield(void) {
    return sohcraft::InGame() && sohcraft::shieldPlayer==GET_PLAYER(gPlayState);
}
extern "C" int SoHCraft_ShieldAllowsAttack(void* at,void* ac) {
    if(!SoHCraft_OwnsShield() || ac!=&GET_PLAYER(gPlayState)->shieldQuad.base)return 1;
    auto* attack=static_cast<Collider*>(at);
    if(!attack || !attack->actor)return 1;
    const auto& source=attack->actor->world.pos;
    return sohcraft::ShieldFaces(sohcraft::Feet(),sohcraft::yaw,{source.x,source.y,source.z});
}
extern "C" void SoHCraft_SyncSpin(void* actor) {sohcraft::SyncSpin(static_cast<Actor*>(actor));}
extern "C" int SoHCraft_LandingFloorType(void* player,int original) {
    using namespace sohcraft;auto* p=static_cast<Player*>(player);
    if(!driving || !applyingLanding)return original;
    return p->actor.floorPoly && std::abs(PhysicsFeet().y-p->actor.floorHeight)<=11
        ?func_80041D4C(&gPlayState->colCtx,p->actor.floorPoly,p->actor.floorBgId):0;
}
extern "C" int SoHCraft_BurningWebContact(void* actor) {
    using namespace sohcraft;
    if(!driving || !InGame() || Scripted() || zeldaSelected!=ITEM_STICK)return false;
    auto* p=GET_PLAYER(gPlayState);auto* web=static_cast<Actor*>(actor);
    if(!web || p->heldItemAction!=PLAYER_IA_DEKU_STICK || p->unk_860==0)return false;
    Vec3f tip{};Actor_WorldToActorCoords(web,&tip,&p->meleeWeaponInfo[0].tip);
    // The clipped tip stops exactly on the collision plane. A flame has volume;
    // numerical/voxel contact must not require it to pass below or through a web.
    if(web->params==0)return std::hypot(tip.x,tip.z)<=78 && std::abs(tip.y)<=8;
    return std::abs(tip.x)<=108 && tip.y>=-8 && tip.y<=208 && std::abs(tip.z)<=8;
}
extern "C" void SoHCraft_BeforeCollision(void) { sohcraft::BeforeCollision(); }
extern "C" void SoHCraft_BeforePlayerUpdate(void) { sohcraft::BeforePlayer(); }
extern "C" float SoHCraft_PlayerWallRadius(float nativeRadius) {
    return sohcraft::driving ? std::max(nativeRadius,13.0f) : nativeRadius;
}
extern "C" void SoHCraft_SyncFloorContact(void* play,void* player) {
    sohcraft::SyncFloorContact(static_cast<PlayState*>(play),static_cast<Player*>(player));
}
extern "C" void SoHCraft_ApplyPlayerInput(void* input) { sohcraft::ApplyPlayerInput(static_cast<Input*>(input)); }
extern "C" int SoHCraft_ExplosiveShouldThrow(void* player,void* actor) {
    using namespace sohcraft;
    if(!driving || !InGame() || player!=GET_PLAYER(gPlayState) || !actor ||
       HeldExplosive(*GET_PLAYER(gPlayState))!=actor)return -1;
    return ExplosiveShouldThrow(*static_cast<Actor*>(actor),(mc.flags&proto::kMcSneaking)!=0);
}
extern "C" int SoHCraft_ReleaseExplosive(void* player,void* actor,int throwing) {
    if(SoHCraft_ExplosiveShouldThrow(player,actor)<0)return 0;
    using namespace sohcraft;
    // The original throw supplies its normal velocity; only its origin/facing
    // follow Steve. Bombchus subsequently use their original ground launch code.
    return SyncExplosivePose(*GET_PLAYER(gPlayState),Feet(),yaw,EyeHeight(),!throwing);
}
extern "C" void SoHCraft_SyncHeldExplosive(void* play,void* player) {
    using namespace sohcraft;
    if(driving && InGame() && play==gPlayState && player==GET_PLAYER(gPlayState))
        SyncExplosivePose(*GET_PLAYER(gPlayState),Feet(),yaw,EyeHeight());
}
extern "C" int SoHCraft_WaterHookActive(void* ptr) {
    using namespace sohcraft;
    return InGame() && ptr==GET_PLAYER(gPlayState) && CVarGetInteger(Enabled,0) && Link::Get().McAlive()
        && !gPlayState->pauseCtx.state && !gPlayState->transitionTrigger && !gPlayState->csCtx.state && !NativeText()
        && (GET_PLAYER(gPlayState)->stateFlags1&PLAYER_STATE1_IN_WATER)
        && (zeldaSelected==ITEM_HOOKSHOT || zeldaSelected==ITEM_LONGSHOT)
        && (hookClickPending || NativeToolHeld() || NativeHookPull(*GET_PLAYER(gPlayState)));
}
extern "C" int SoHCraft_HookshotWaterUse(void* ptr,int itemAction) {
    using namespace sohcraft;
    return InGame() && ptr==GET_PLAYER(gPlayState) && CVarGetInteger(Enabled,0) && Link::Get().McAlive()
        && hookClickPending && itemNeedsActivation && !NativeSequence()
        && (itemAction==PLAYER_IA_HOOKSHOT || itemAction==PLAYER_IA_LONGSHOT);
}
extern "C" void SoHCraft_SyncHookshot(void* play,void* ptr) {
    using namespace sohcraft;
    if(!InGame() || play!=gPlayState || ptr!=GET_PLAYER(gPlayState) || !CVarGetInteger(Enabled,0)
        || !Link::Get().McAlive() || UsesNativeCamera(gPlayState))return;
    auto* player=static_cast<Player*>(ptr);
    if(player->heldItemAction!=PLAYER_IA_HOOKSHOT && player->heldItemAction!=PLAYER_IA_LONGSHOT)return;
    auto feet=NativeFeet();
    player->unk_3C8={float(feet.x),float(feet.y+EyeHeight()*UnitsPerBlock),float(feet.z)};
    if(player->heldActor && player->heldActor->id==ACTOR_ARMS_HOOK)SoHCraft_ToolLaunch(player->heldActor);
}
extern "C" void SoHCraft_ToolLaunch(void* ptr) {
    using namespace sohcraft;
    if(!ptr || !InGame() || !CVarGetInteger(Enabled,0) || !Link::Get().McAlive()
        || UsesNativeCamera(gPlayState) || (!NativeProjectileTool(zeldaSelected)&&!hookClickPending))return;
    auto* actor=static_cast<Actor*>(ptr);
    if(actor->id!=ACTOR_ARMS_HOOK && actor->id!=ACTOR_EN_BOOM)return;
    bool clicked=actor->id==ACTOR_ARMS_HOOK && hookClickPending && !actor->parent;
    float shotYaw=clicked?hookClickYaw:yaw,shotPitch=clicked?hookClickPitch:pitch;
    auto launch=ToolLaunchPoint(NativeFeet(),EyeHeight(),shotYaw,shotPitch);
    actor->world.pos=actor->prevPos={float(launch.x),float(launch.y),float(launch.z)};
    // Click-fired tools always follow the crosshair, including a boomerang
    // when the native player still has an unrelated focus actor cached.
    actor->world.rot={s16(shotPitch*65536.0f/360.0f),MinecraftYawToZelda(shotYaw),0};
    actor->shape.rot=actor->world.rot;
    if(clicked)hookClickPending=false;
}
extern "C" int SoHCraft_HookshotDraw(void* play,void* ptr,void* chainAnchor) {
    using namespace sohcraft;
    if(!ptr || !chainAnchor || !InGame() || play!=gPlayState || !CVarGetInteger(Enabled,0)
        || !Link::Get().McAlive() || !(mc.flags&proto::kMcInWorld) || UsesNativeCamera(gPlayState))return 1;
    auto* actor=static_cast<Actor*>(ptr);auto* p=GET_PLAYER(gPlayState);
    if(actor->id!=ACTOR_ARMS_HOOK || (actor->parent!=&p->actor && p->heldActor!=actor && p->actor.parent!=actor))return 1;
    auto feet=NativeFeet();auto eye=feet;eye.y+=EyeHeight()*UnitsPerBlock;
    if(!HookTipVisible(p->heldActor==actor,mc.cameraMode==0,{actor->world.pos.x,actor->world.pos.y,actor->world.pos.z},eye))return 0;
    auto hand=ToolHandPoint(feet,EyeHeight(),yaw,pitch);
    *static_cast<Vec3f*>(chainAnchor)={float(hand.x),float(hand.y),float(hand.z)};
    return 1;
}
extern "C" void SoHCraft_ApplyDialogueInput(void* play) { sohcraft::ApplyDialogueInput(static_cast<PlayState*>(play)); }
extern "C" void SoHCraft_ApplyOcarinaInput(void* input) {
    using namespace sohcraft;
    if(!input||!ocarinaInputReady.load())return;
    auto* controls=static_cast<Input*>(input);
    controls->cur.button=0;controls->rel.stick_x=controls->rel.stick_y=0;
    const CONTROLLERBUTTONS_T buttons[]={BTN_A|BTN_CUSTOM_OCARINA_NOTE_D4,BTN_CDOWN|BTN_CUSTOM_OCARINA_NOTE_F4,
        BTN_CRIGHT|BTN_CUSTOM_OCARINA_NOTE_A4,BTN_CLEFT|BTN_CUSTOM_OCARINA_NOTE_B4,BTN_CUP|BTN_CUSTOM_OCARINA_NOTE_D5};
    for(int i=0;i<5;++i)if(GetAsyncKeyState('1'+i)&0x8000)controls->cur.button|=buttons[i];
    unsigned target=songTarget.load();
    if(target>=ITEM_SONG_MINUET&&target<=ITEM_SONG_STORMS && ocarinaSongReady.load()) {
        auto now=GetTickCount64();if(!songStarted)songStarted=now+500;
        if(now>=songStarted){unsigned step=unsigned((now-songStarted)/350),part=unsigned((now-songStarted)%350);
            const auto& song=gOcarinaSongNotes[target-ITEM_SONG_MINUET];
            if(step<song.len && part<200)controls->cur.button|=buttons[std::min(4,int(song.notesIdx[step]))];
            if(step>=song.len){songTarget=ITEM_NONE;songStarted=0;}}
    }
    int cancel=ocarinaCancelVk.load();
    if(cancel && (GetAsyncKeyState(cancel)&0x8000)){controls->cur.button|=BTN_B;songTarget=ITEM_NONE;songStarted=0;}
}
extern "C" void SoHCraft_DrawPlayerItems(void* play,void* player) {
    auto* p=static_cast<Player*>(player);
    if(!p || p->unk_862<=0) return;
    sGetItemRefPos=p->bodyPartsPos[PLAYER_BODYPART_HEAD];
    Player_DrawGetItem(static_cast<PlayState*>(play),p);
}
extern "C" int SoHCraft_SwordHit(void* info) {
    for(unsigned i=0;i<sohcraft::attackCount;++i)if(info==&sohcraft::attackSlots[i].info)return sohcraft::attackSlots[i].swordHit;
    return 0;
}
extern "C" void SoHCraft_AimOrb(void* actor,void* target,void* info) {
    if(!actor||!target||!SoHCraft_SwordHit(info))return;
    auto* orb=static_cast<Actor*>(actor);auto* to=static_cast<Vec3f*>(target);
    auto aim=sohcraft::OrbAim({orb->world.pos.x,orb->world.pos.y,orb->world.pos.z},{to->x,to->y,to->z});
    orb->world.rot.x=aim.x;orb->world.rot.y=aim.y;
}
extern "C" void SoHCraft_CombatBeforeDamage(void) { sohcraft::CombatBeforeDamage(); }
extern "C" void SoHCraft_SyncHeldStick(void* play,void* player) {
    if(sohcraft::InGame() && play==gPlayState && player==GET_PLAYER(gPlayState))sohcraft::SyncHeldStickPose();
}
extern "C" void SoHCraft_CombatAfterDamage(void) { sohcraft::CombatAfterDamage(); }
extern "C" void SoHCraft_UpdateBlockCollision(void* play) {
    auto* state=static_cast<PlayState*>(play);
    if(state && sohcraft::InGame()) {
        sohcraft::blockCollision.Update(state,sohcraft::CurrentWorld());
        sohcraft::UpdateHeldStick();
    }
}
extern "C" void SoHCraft_RecordSkyMatrix(void* matrix) {
    if(!matrix || !sohcraft::InGame()) return;
    MtxF source;auto* address=static_cast<Mtx*>(matrix);
    Matrix_MtxToMtxF(address,&source);
    sohcraft::skyMatrices.Record(address,source,gPlayState->view.eye);
}
void SoHCraft_AdjustMatrices(std::unordered_map<Mtx*,MtxF>& matrices) {
    if(!sohcraft::MinecraftPresentation())return;
    if(!sohcraft::NativeView()) {
        sohcraft::Camera();
        auto& v=gPlayState->view;
        if(v.viewingPtr) {
            MtxF m;guLookAtF(m.mf,v.eye.x,v.eye.y,v.eye.z,v.lookAt.x,v.lookAt.y,v.lookAt.z,0,1,0);
            matrices[v.viewingPtr]=m;
        }
        sohcraft::skyMatrices.Apply(matrices,v.eye);
    }
    if(auto* avatar=sohcraft::renderer.AvatarMatrix();avatar && sohcraft::ReplacesPlayer()) {
        sohcraft::Point p=sohcraft::AvatarFeet();MtxF m{};m.xx=m.yy=m.zz=sohcraft::BlockRenderer::AvatarMatrixScale();m.ww=1;m.xw=p.x;m.yw=p.y;m.zw=p.z;
        matrices[avatar]=m;
    }
}
extern "C" int SoHCraft_DrawInventoryPlayer(void* play) {
    if(play!=gPlayState || !sohcraft::ReplacesPlayer())return 0;
    return sohcraft::renderer.AttachInventoryAvatar(static_cast<PlayState*>(play));
}
extern "C" int SoHCraft_TerrainDug(void* polygon,void* vertices,float x,float y,float z) {
    if(!gPlayState || sohcraft::terrain.Empty())return 0;
    const auto* header=gPlayState->colCtx.colHeader;
    const auto* poly=static_cast<CollisionPoly*>(polygon);
    if(!header || vertices!=header->vtxList || reinterpret_cast<uintptr_t>(poly)<reinterpret_cast<uintptr_t>(header->polyList) ||
       reinterpret_cast<uintptr_t>(poly)>=reinterpret_cast<uintptr_t>(header->polyList+header->numPolygons))return 0;
    constexpr double inward=.004;
    return sohcraft::terrain.IsDug({x-COLPOLY_GET_NORMAL(poly->normal.x)*inward,
        y-COLPOLY_GET_NORMAL(poly->normal.y)*inward,z-COLPOLY_GET_NORMAL(poly->normal.z)*inward});
}
#else
extern "C" int SoHCraft_TerrainDug(void*,void*,float,float,float) {return 0;}
extern "C" int SoHCraft_DrawInventoryPlayer(void*) { return 0; }
extern "C" void SoHCraft_Present(void) {}
extern "C" int SoHCraft_IsDriving(void) { return 0; }
extern "C" int SoHCraft_MarketReDeadFreeze(void) { return 0; }
extern "C" int SoHCraft_ReplacesPlayer(void) { return 0; }
extern "C" int SoHCraft_UsesMinecraftHud(void) { return 0; }
extern "C" void SoHCraft_DrawMinecraftOverlay(void*) {}
extern "C" int SoHCraft_HasReflectingShield(void) { return 0; }
extern "C" int SoHCraft_OwnsShield(void) { return 0; }
extern "C" int SoHCraft_ShieldAllowsAttack(void*,void*) { return 1; }
extern "C" void SoHCraft_SyncSpin(void*) {}
extern "C" int SoHCraft_LandingFloorType(void*,int original) {return original;}
extern "C" int SoHCraft_BurningWebContact(void*) {return 0;}
extern "C" void SoHCraft_BeforeCollision(void) {}
extern "C" void SoHCraft_BeforePlayerUpdate(void) {}
extern "C" float SoHCraft_PlayerWallRadius(float nativeRadius) { return nativeRadius; }
extern "C" void SoHCraft_SyncFloorContact(void*,void*) {}
extern "C" void SoHCraft_ApplyPlayerInput(void*) {}
extern "C" int SoHCraft_ExplosiveShouldThrow(void*,void*) {return -1;}
extern "C" int SoHCraft_ReleaseExplosive(void*,void*,int) {return 0;}
extern "C" void SoHCraft_SyncHeldExplosive(void*,void*) {}
extern "C" int SoHCraft_HookshotWaterUse(void*,int) {return 0;}
extern "C" int SoHCraft_WaterHookActive(void*) {return 0;}
extern "C" void SoHCraft_SyncHookshot(void*,void*) {}
extern "C" void SoHCraft_ToolLaunch(void*) {}
extern "C" int SoHCraft_HookshotDraw(void*,void*,void*) {return 1;}
extern "C" void SoHCraft_ApplyDialogueInput(void*) {}
extern "C" void SoHCraft_DrawPlayerItems(void*,void*) {}
extern "C" void SoHCraft_SyncHeldStick(void*,void*) {}
extern "C" int SoHCraft_SwordHit(void*) { return 0; }
extern "C" void SoHCraft_AimOrb(void*,void*,void*) {}
extern "C" void SoHCraft_CombatBeforeDamage(void) {}
extern "C" void SoHCraft_CombatAfterDamage(void) {}
extern "C" void SoHCraft_RecordSkyMatrix(void*) {}
extern "C" void SoHCraft_UpdateBlockCollision(void*) {}
void SoHCraft_AdjustMatrices(std::unordered_map<Mtx*,MtxF>&) {}
#endif
