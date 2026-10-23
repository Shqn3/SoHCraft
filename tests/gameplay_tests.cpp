#include "SharedHealth.h"
#include "ShieldGeometry.h"
#include "NativeUi.h"
#include "NativeExplosives.h"
#include "NativeCucco.h"
#include "NativeBoots.h"
#include "FallMotion.h"
#include "Footsteps.h"
#include "NativeTraversal.h"
#include "NativeVault.h"
#include "VaultJumpInput.h"
#include "EnemyMovement.h"
#include "UnderwaterPickup.h"
#include "NativeTools.h"
#include "NativeHorse.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
int main() {
    Player bootWearer{};bootWearer.currentBoots=PLAYER_BOOTS_KOKIRI;
    assert(!MinecraftHoverSupport(bootWearer,proto::kMcHovering));
    bootWearer.currentBoots=PLAYER_BOOTS_IRON;assert(!MinecraftHoverSupport(bootWearer,proto::kMcHovering));
    bootWearer.currentBoots=PLAYER_BOOTS_HOVER;assert(!MinecraftHoverSupport(bootWearer,0));
    assert(MinecraftHoverSupport(bootWearer,proto::kMcHovering));
    for(unsigned invalid:{proto::kMcDead,proto::kMcSwimming,proto::kMcFlying})
        assert(!MinecraftHoverSupport(bootWearer,proto::kMcHovering|invalid));
    Player cuccoCarrier{};Actor cucco{};cucco.id=ACTOR_EN_NIW;cucco.update=[](Actor*,PlayState*){};
    assert(!HeldCucco(cuccoCarrier));cuccoCarrier.heldActor=&cucco;assert(!HeldCucco(cuccoCarrier));
    cuccoCarrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR;assert(!HeldCucco(cuccoCarrier));
    cucco.parent=&cuccoCarrier.actor;assert(HeldCucco(cuccoCarrier)==&cucco);
    cucco.id=ACTOR_EN_BOM;assert(!HeldCucco(cuccoCarrier));cucco.id=ACTOR_EN_NIW;
    cucco.update=nullptr;assert(!HeldCucco(cuccoCarrier));cucco.update=[](Actor*,PlayState*){};
    cuccoCarrier.stateFlags1|=PLAYER_STATE1_GETTING_ITEM;assert(!HeldCucco(cuccoCarrier));
    cuccoCarrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR|PLAYER_STATE1_DEAD;assert(!HeldCucco(cuccoCarrier));
    cuccoCarrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR;cucco.parent=nullptr;assert(!HeldCucco(cuccoCarrier));
    Player rider{};Actor horse{};horse.id=ACTOR_EN_HORSE;horse.update=[](Actor*,PlayState*){};
    assert(!NativeHorseRiding(rider));rider.rideActor=&horse;
    assert(!NativeHorseRiding(rider));rider.stateFlags1|=PLAYER_STATE1_ON_HORSE;
    assert(NativeHorseRiding(rider));horse.id=ACTOR_ARMS_HOOK;assert(!NativeHorseRiding(rider));
    horse.id=ACTOR_EN_HORSE;horse.update=nullptr;assert(!NativeHorseRiding(rider));
    HookRecovery hook;hook.Tick(false,true,true,false);assert(!hook.active);
    hook.Tick(true,false,false,false);assert(hook.active);
    for(int i=0;i<80;i++){hook.Tick(false,true,false,false);assert(hook.active);}
    for(int i=0;i<8;i++){hook.Tick(false,false,true,false);assert(hook.active);}
    hook.Tick(false,false,true,false);assert(!hook.active);
    hook.Tick(true,false,false,false);hook.Tick(false,false,false,false);assert(!hook.active);
    hook.Tick(true,false,false,false);hook.Tick(false,true,true,true);assert(!hook.active);
    NativeHorseInput ride;Input input{};
    ride.Capture(proto::kMcRideForward|proto::kMcRideRight|proto::kMcRideAction);
    ride.Apply(input,proto::kMcRideForward|proto::kMcRideRight,false,false);
    assert(input.rel.stick_x==60&&input.rel.stick_y==60&&(input.press.button&BTN_A));
    input={};ride.Apply(input,proto::kMcRideForward,false,false);
    assert(input.cur.button&BTN_A);assert(!(input.press.button&BTN_A));
    ride.Capture(0);input={};ride.Apply(input,proto::kMcRideBack|proto::kMcRideLeft,false,false);
    assert(input.rel.stick_x==-60&&input.rel.stick_y==-60&&!input.press.button&&!input.cur.button);
    ride.Capture(proto::kMcRideAction);ride.Capture(0);input={};ride.Apply(input,0,false,false);
    assert(input.press.button&BTN_A); // a display-frame tap survives until the native tick
    input={};ride.Apply(input,proto::kMcRideLeft|proto::kMcRideRight|proto::kMcRideForward|proto::kMcRideBack,false,false);
    assert(input.rel.stick_x==0&&input.rel.stick_y==0&&!input.press.button);
    ride.Reset();input={};ride.Apply(input,proto::kMcRideRight,true,true);
    assert(input.rel.stick_x==-60&&(input.press.button&BTN_A));
    for(float y:{0.f,90.f,-90.f,179.f})for(float p:{-80.f,0.f,60.f}) {
        Point feet{120,40,-300};auto origin=ToolLaunchPoint(feet,1.62,y,p);
        double dx=origin.x-feet.x,dy=origin.y-feet.y-1.62*UnitsPerBlock,dz=origin.z-feet.z;
        assert(std::abs(std::sqrt(dx*dx+dy*dy+dz*dz)-8)<0.00001);
        assert((p>0 && dy<0)||(p<0 && dy>0)||(p==0 && std::abs(dy)<0.00001));
        for(double height:{0.77,0.93,1.19,1.62}) {
            auto hand=ToolHandPoint(feet,height,y,p);
            double hx=hand.x-feet.x,hy=hand.y-feet.y-height*UnitsPerBlock,hz=hand.z-feet.z;
            double yr=y*3.141592653589793/180,pr=p*3.141592653589793/180;
            double side=-hx*std::cos(yr)-hz*std::sin(yr);
            double up=-hx*std::sin(yr)*std::sin(pr)+hy*std::cos(pr)+hz*std::cos(yr)*std::sin(pr);
            assert(std::abs(side-11*height/1.62)<0.00001);
            assert(std::abs(up+14*height/1.62)<0.00001);
        }
    }
    assert(!HookTipVisible(true,false,{100,0,0},{0,0,0}));
    assert(!HookTipVisible(false,true,{0,0,47.99},{0,0,0}));
    assert(HookTipVisible(false,true,{0,0,48},{0,0,0}));
    assert(HookTipVisible(false,false,{0,0,0},{0,0,0}));

    Actor ocarina{};ocarina.id=ACTOR_ITEM_OCARINA;ocarina.params=3;
    ocarina.update=ocarina.draw=[](Actor*,PlayState*){};
    ocarina.world.pos={299,-140,884};
    Point submerged{299,-140,884};
    assert(UnderwaterOcarinaInRange(ocarina,submerged));
    assert(UnderwaterOcarinaInRange(ocarina,{328.99,-90.01,884}));
    assert(!UnderwaterOcarinaInRange(ocarina,{329,-140,884}));
    assert(!UnderwaterOcarinaInRange(ocarina,{299,-90,884}));
    assert(!UnderwaterOcarinaInRange(ocarina,{299,-190,884}));
    assert(!UnderwaterOcarinaInRange(ocarina,{NAN,-140,884}));
    for(int prop:{0,1,2}){ocarina.params=prop;assert(!UnderwaterOcarinaInRange(ocarina,submerged));}
    ocarina.params=3;ocarina.id=ACTOR_EN_ITEM00;assert(!UnderwaterOcarinaInRange(ocarina,submerged));
    ocarina.id=ACTOR_ITEM_OCARINA;ocarina.parent=&ocarina;assert(!UnderwaterOcarinaInRange(ocarina,submerged));
    ocarina.parent=nullptr;ocarina.draw=nullptr;assert(!UnderwaterOcarinaInRange(ocarina,submerged));
    ocarina.draw=ocarina.update;ocarina.update=nullptr;assert(!UnderwaterOcarinaInRange(ocarina,submerged));
    for(double eye:{0.77,0.93,1.19,1.43}) {
        assert(UnderwaterPickupSubmerged(submerged,eye,-60));
        assert(!UnderwaterPickupSubmerged({299,-60-eye*40,884},eye,-60));
        assert(!UnderwaterPickupSubmerged({299,-60,884},eye,-60));
    }
    assert(!UnderwaterPickupSubmerged(submerged,NAN,-60));
    assert(!UnderwaterPickupSubmerged(submerged,0,-60));
    assert(!UnderwaterPickupSubmerged(submerged,1.43,NAN));
    Player carrier{};Actor explosive{};
    explosive.id=ACTOR_EN_BOM;explosive.parent=&carrier.actor;
    explosive.update=[](Actor*,PlayState*){};
    carrier.heldActor=&explosive;carrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR;
    assert(HeldExplosive(carrier)==&explosive);
    assert(ExplosiveShouldThrow(explosive,false) && !ExplosiveShouldThrow(explosive,true));
    for(float yaw:{0.f,90.f,180.f,-90.f})for(double eye:{1.43,0.93,0.77}) {
        assert(SyncExplosivePose(carrier,{120,-731,230},yaw,eye));
        assert(explosive.world.pos.x==120 && explosive.world.pos.z==230);
        assert(std::abs(explosive.world.pos.y-(-731+eye*40+12))<0.001);
        assert(SyncExplosivePose(carrier,{120,-731,230},yaw,eye,true));
        assert(explosive.world.pos.y==-731);
        assert(std::abs(std::hypot(explosive.world.pos.x-120,explosive.world.pos.z-230)-18)<0.001);
        assert(explosive.world.rot.y==MinecraftYawToZelda(yaw));
    }
    assert(!SyncExplosivePose(carrier,{120,-731,230},NAN,1.43));
    explosive.id=ACTOR_EN_BOMBF;explosive.params=0;
    assert(HeldExplosive(carrier)==&explosive);
    assert(ExplosiveShouldThrow(explosive,false)&&!ExplosiveShouldThrow(explosive,true));
    assert(SyncExplosivePose(carrier,{120,-731,230},90,0.93));
    assert(std::abs(explosive.world.pos.y-(-731+0.93*40+12))<.001);
    assert(SyncExplosivePose(carrier,{120,-731,230},90,0.93,true));
    assert(explosive.world.pos.y==-731&&std::abs(explosive.world.pos.x-102)<.001);
    explosive.params=-1;assert(!HeldExplosive(carrier));assert(!ExplosiveShouldThrow(explosive,false));
    explosive.params=1;assert(!HeldExplosive(carrier));assert(!ExplosiveShouldThrow(explosive,false));
    explosive.params=0;carrier.stateFlags1|=PLAYER_STATE1_GETTING_ITEM;assert(!HeldExplosive(carrier));
    carrier.stateFlags1=0;assert(!HeldExplosive(carrier));
    carrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR;explosive.update=nullptr;assert(!HeldExplosive(carrier));
    explosive.update=[](Actor*,PlayState*){};
    ExplosiveUseInput explosiveInput;
    assert(!explosiveInput.Tick(true,false,false)); // first inventory-bomb use/pickup
    assert(!explosiveInput.Tick(true,false,true));  // becoming carried does not throw
    assert(explosiveInput.Capturing());
    for(int i=0;i<60;i++)assert(!explosiveInput.Tick(true,true,true));
    assert(!explosiveInput.Tick(false,false,true));
    assert(!explosiveInput.Capturing());
    assert(explosiveInput.Tick(true,false,true));
    assert(explosiveInput.Capturing());
    assert(!explosiveInput.Tick(true,false,true));
    assert(!explosiveInput.Tick(true,false,false)); // released/exploded body, same held press
    assert(explosiveInput.Capturing());
    assert(!explosiveInput.Tick(false,false,true));
    assert(!explosiveInput.Capturing());
    assert(explosiveInput.Tick(false,true,true));   // a complete short tap between presents
    assert(!explosiveInput.Tick(true,false,false)); // menus/native ownership consume the edge
    assert(!explosiveInput.Tick(true,false,true));
    assert(!explosiveInput.Tick(false,false,false));
    assert(explosiveInput.Tick(true,false,true));
    explosive.id=ACTOR_EN_BOM_CHU;assert(HeldExplosive(carrier));
    assert(!ExplosiveShouldThrow(explosive,false) && !ExplosiveShouldThrow(explosive,true));
    carrier.stateFlags1|=PLAYER_STATE1_GETTING_ITEM;assert(!HeldExplosive(carrier));
    carrier.stateFlags1=PLAYER_STATE1_CARRYING_ACTOR;
    explosive.parent=nullptr;assert(!HeldExplosive(carrier));
    explosive.parent=&carrier.actor;explosive.id=ACTOR_EN_NIW;assert(!HeldExplosive(carrier));
    std::cout<<"PASS: native explosive ownership, stationary throw/crouch placement, Bombchu deployment and scaled held/released pose\n";
    Player enemyVictim{};assert(!NativeEnemyMovement(enemyVictim));
    enemyVictim.actor.freezeTimer=40;assert(NativeEnemyMovement(enemyVictim));
    enemyVictim.actor.freezeTimer=1;assert(NativeEnemyMovement(enemyVictim));
    enemyVictim.actor.freezeTimer=0;assert(!NativeEnemyMovement(enemyVictim));
    enemyVictim.knockbackType=PLAYER_KNOCKBACK_LARGE;assert(NativeEnemyMovement(enemyVictim));
    enemyVictim.stateFlags1=PLAYER_STATE1_DAMAGED;enemyVictim.knockbackType=PLAYER_KNOCKBACK_NONE;
    assert(NativeEnemyMovement(enemyVictim)); // Impulse is consumed before the flight ends.
    enemyVictim.stateFlags1=0;assert(!NativeEnemyMovement(enemyVictim));
    for(auto flag:{PLAYER_STATE2_GRABBED_BY_ENEMY,PLAYER_STATE2_FROZEN}) {
        enemyVictim.stateFlags2=flag;assert(NativeEnemyMovement(enemyVictim));
    }
    enemyVictim.stateFlags2=0;
    ClimbingMirror climbing;climbing.Apply(enemyVictim,true);
    assert(enemyVictim.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER);
    assert(!NativeEnemyMovement(enemyVictim));
    climbing.Release(&enemyVictim);assert(!(enemyVictim.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER));
    climbing.Apply(enemyVictim,true);climbing.Apply(enemyVictim,false);
    assert(!(enemyVictim.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER));
    enemyVictim.stateFlags1=PLAYER_STATE1_CLIMBING_LADDER;
    climbing.Apply(enemyVictim,true);climbing.Release(&enemyVictim);
    assert(enemyVictim.stateFlags1&PLAYER_STATE1_CLIMBING_LADDER); // Real native climb remains owned by Zelda.
    climbing.Release(nullptr);
    EnemyAwareness awareness;
    awareness.Sample({0,0,0},proto::kMcOnGround);assert(!awareness.step);
    awareness.Sample({2,0,0},proto::kMcOnGround);assert(awareness.step);
    awareness.Apply(enemyVictim,proto::kMcOnGround);assert(enemyVictim.stateFlags2&PLAYER_STATE2_FOOTSTEP);
    awareness.Sample({4,0,0},proto::kMcOnGround);assert(!awareness.step);
    awareness.Sample({4,0,0},proto::kMcOnGround);assert(!awareness.step);
    awareness.Apply(enemyVictim,0);assert(enemyVictim.stateFlags1&PLAYER_STATE1_FREEFALL);
    awareness.Apply(enemyVictim,proto::kMcOnGround);assert(!(enemyVictim.stateFlags1&PLAYER_STATE1_FREEFALL));
    awareness.Sample({4,0,0},proto::kMcClimbing);awareness.Apply(enemyVictim,proto::kMcClimbing);
    assert(enemyVictim.stateFlags2&PLAYER_STATE2_STATIONARY_LADDER);
    awareness.Sample({4,2,0},proto::kMcClimbing);awareness.Apply(enemyVictim,proto::kMcClimbing);
    assert(!(enemyVictim.stateFlags2&PLAYER_STATE2_STATIONARY_LADDER));
    std::cout<<"PASS: ReDead freeze expiry, pending Moblin impulse through damaged flight/recovery, enemy grabs/frozen state, borrowed vine climbing flag and native ladder ownership\n";
    SharedHealth h;h.Begin(0);proto::SkyState sky{};proto::McState mc{};
    h.Export(48,48,sky);assert(sky.health==6 && sky.maxHealth==6 && sky.healthRevision==1);
    mc.healthSession=h.session;mc.healthRevision=1;mc.healthDelta=-2;
    assert(h.Import(48,48,mc)==32);assert(h.Import(32,48,mc)==32);
    h.Export(32,48,sky);assert(sky.health==4 && sky.healthDeltaBaseline==-2);
    // Native healing while a Minecraft hit is in flight: add that hit to the healed value.
    mc.healthDelta=-3;assert(h.Import(48,48,mc)==40);
    h.Export(40,64,sky);assert(sky.maxHealth==8);
    // Fractional Minecraft damage is accumulated, never lost on every frame.
    int health=40;for(int i=1;i<=8;++i) {mc.healthDelta=-3-i/64.0;health=h.Import(health,64,mc);}
    assert(health==39);
    mc.healthDelta=0;assert(h.Import(39,64,mc)==39); // An old client cannot heal Zelda.
    h.Export(39,64,sky);assert(sky.healthDeltaBaseline==0);
    mc.healthDelta=-1;assert(h.Import(39,64,mc)==31); // Later damage remains countable.
    mc.healthDelta=-100;assert(h.Import(31,64,mc)==0);
    mc.healthDelta=-99;assert(h.Import(0,64,mc)==0);
    h.Begin(1);assert(h.Import(48,48,mc)==48);h.Export(48,48,sky);
    assert(sky.healthDeltaBaseline==0 && sky.healthRevision==1);
    MessageContext message{};
    assert(!NativeTextActive(message));message.msgLength=30;
    for(auto mode:{MSGMODE_TEXT_START,MSGMODE_TEXT_DISPLAYING,MSGMODE_TEXT_AWAIT_INPUT,
                  MSGMODE_TEXT_AWAIT_NEXT,MSGMODE_TEXT_DONE,MSGMODE_TEXT_CLOSING,MSGMODE_PAUSED}) {
        message.msgMode=mode;assert(NativeTextActive(message));
    }
    assert(!NativeTextAcceptsInput(message)); // Actor-owned pauses are not dismissible text.
    message.msgLength=0;assert(!NativeTextActive(message));message.msgLength=30;
    for(auto mode:{MSGMODE_NONE,MSGMODE_OCARINA_PLAYING,MSGMODE_MEMORY_GAME_PLAYER_PLAYING}) {
        message.msgMode=mode;assert(!NativeTextActive(message));assert(!NativeTextAcceptsInput(message));
    }
    assert(NativeUiAxis(true,false)==60 && NativeUiAxis(false,true)==-60);
    assert(NativeUiAxis(true,true)==0 && NativeUiAxis(false,false)==0);
    // Cover both ages and crouching; the guard follows yaw, with no rear protection.
    for(float yaw:{0.f,90.f,180.f,-90.f,179.9f,-179.9f}) for(double eye:{1.43,0.93,1.19,0.77}) {
        auto v=ShieldGeometry({100,20,300},yaw,eye);
        double angle=-yaw*3.141592653589793/180;
        for(auto p:v) {
            assert(std::abs((p.x-100)*std::sin(angle)+(p.z-300)*std::cos(angle)-ShieldForward)<0.001);
            assert(p.y>=20 && p.y<=20+eye*40+10.001);
        }
        assert(v[2].y==20 && std::abs(v[0].y-(20+eye*40+10))<0.001);
        assert(std::hypot(v[0].x-v[1].x,v[0].z-v[1].z)==2*ShieldHalfWidth ||
               std::abs(std::hypot(v[0].x-v[1].x,v[0].z-v[1].z)-2*ShieldHalfWidth)<0.001);
        auto m=ShieldReflectionMatrix({100,20,300},yaw,eye);
        double reflected=std::atan2(m.xz,m.zz)+3.141592653589793;
        assert(std::abs(std::sin(reflected)-std::sin(angle))<0.001);
        assert(std::abs(std::cos(reflected)-std::cos(angle))<0.001);
        Point front{100+30*std::sin(angle),20,300+30*std::cos(angle)};
        Point back{100-30*std::sin(angle),20,300-30*std::cos(angle)};
        assert(ShieldFaces({100,20,300},yaw,front));assert(!ShieldFaces({100,20,300},yaw,back));
    }
    assert(!ShieldFaces({0,0,0},NAN,{0,0,30}));
    Collider guard{},body{},enemy{};Collider* entries[6]={&body,&guard,&enemy,&guard,&guard,nullptr};s16 count=5;
    RemoveShieldCollider(entries,count,&guard);
    assert(count==2 && entries[0]==&body && entries[1]==&enemy && !entries[2] && !entries[4]);
    RemoveShieldCollider(entries,count,&guard);assert(count==2);
    std::cout<<"PASS: native text classification, ocarina separation, opposing menu axes, age/crouch shield coverage, front/rear guard direction and duplicate removal\n";
    FallMotion fall;fall.Tick(1000,true,false);fall.Tick(1100,false,false);fall.Tick(400,false,false);
    assert(fall.distance==700 && !fall.landed);fall.Tick(100,true,false);
    assert(fall.distance==1000 && fall.landed);fall.Tick(100,true,false);
    assert(fall.distance==1000 && !fall.landed);fall.Tick(100,true,false);fall.Tick(100,true,false);assert(fall.distance==0);
    fall.Tick(900,false,false);fall.Tick(500,false,true);assert(fall.distance==0);
    fall.Tick(200,true,false);assert(fall.distance==300); // The fall starts when leaving a vine.
    fall.Reset();fall.Tick(-500,true,false);assert(fall.distance==0 && !fall.landed);
    fall.Tick(NAN,false,false);assert(!fall.initialized);
    {
        FootstepCadence steps;int count=0;
        assert(!steps.Tick(0,0,true,true)); // the first sample only sets the position
        for(int i=1;i<=105;i++) count+=steps.Tick(i*0.2,0,true,true); // 21 blocks of walking
        assert(count==12); // one step per 1/0.6 block, as Minecraft's move distance
        count=0;for(int i=0;i<20;i++) count+=steps.Tick(21,0,true,true);assert(count==0); // standing still
        assert(!steps.Tick(22.5,0,false,true)); // airborne: distance counts, no step yet
        assert(!steps.Tick(22.6,0,false,true));
        assert(steps.Tick(22.7,0,true,true)); // landing after a stride steps at once
        assert(!steps.Tick(41,0,true,true)); // a teleport never steps
        assert(steps.travelled==0);
        assert(!steps.Tick(42,0,true,false) && steps.travelled==0); // swimming/riding/native control: no steps
        steps.Tick(NAN,0,true,true);assert(!steps.initialized);
        assert(FootstepSpeed(true,false)>FootstepSpeed(false,false) && FootstepSpeed(false,false)>FootstepSpeed(false,true));
    }
    NativeGrabLatch grab;assert(grab.Tick(true,false));assert(grab.Tick(true,false));
    assert(!grab.Tick(true,true));assert(!grab.Tick(true,false));assert(!grab.Tick(false,false));
    assert(grab.Tick(true,false));grab.Reset();assert(!grab.held);
    NativeTraversalKeys keys;keys.Capture(1);keys.Capture(0);
    assert(keys.Consume(0)==1);assert(keys.Consume(0)==0);
    keys.Capture(-1);assert(keys.Consume(1)==1);assert(keys.Consume(0)==0);
    keys.Capture(1);keys.Reset();assert(keys.Consume(0)==0);
    Player traversal{};assert(!NativeTraversal(traversal));
    for(auto flag:{PLAYER_STATE2_CRAWLING,PLAYER_STATE2_GRABBING_DYNAPOLY,PLAYER_STATE2_MOVING_DYNAPOLY}) {
        traversal.stateFlags2=flag;assert(NativeTraversal(traversal));
    }
    traversal.stateFlags2=PLAYER_STATE2_DO_ACTION_ENTER;assert(!NativeTraversal(traversal));
    for(int facing:{-32768,-16384,0,16384}) for(int camera:{-32768,-16384,0,16384}) for(int direction:{-1,0,1}) {
        auto stick=NativeTraversalStick(false,s16(facing),s16(camera),direction);
        double angle=camera*3.141592653589793/32768.0;
        double dx=-stick.x*std::cos(angle)+stick.y*std::sin(angle);
        double dz=stick.x*std::sin(angle)+stick.y*std::cos(angle);
        assert(std::abs(dx-direction*60*std::sin(facing*3.141592653589793/32768))<0.01);
        assert(std::abs(dz-direction*60*std::cos(facing*3.141592653589793/32768))<0.01);
        auto crawl=NativeTraversalStick(true,s16(facing),s16(camera),direction);assert(crawl.x==0 && crawl.y==direction*60);
        auto mirror=NativeTraversalStick(false,s16(facing),s16(camera),direction,true);assert(mirror.x==-stick.x && mirror.y==stick.y);
    }
    Player ledge{};PlayerAgeProperties age{};CollisionPoly wall{};
    age.unk_0C=111;ledge.ageProperties=&age;ledge.actor.wallPoly=&wall;
    wall.normal.z=-32767;ledge.distToInteractWall=12;ledge.yDistToLedge=80;ledge.ledgeClimbType=4;
    assert(VaultEligible(ledge,true,true,false,false,false,0));
    assert(!VaultEligible(ledge,false,true,false,false,false,0));
    assert(!VaultEligible(ledge,true,false,false,false,false,0));
    assert(!VaultEligible(ledge,true,true,true,false,false,0));
    assert(!VaultEligible(ledge,true,true,false,true,false,0));
    assert(!VaultEligible(ledge,true,true,false,false,true,0));
    assert(!VaultEligible(ledge,true,true,false,false,false,90));
    assert(!VaultEligible(ledge,true,true,false,false,false,180));
    age.unk_0C=71;assert(!VaultEligible(ledge,true,true,false,false,false,0));
    ledge.yDistToLedge=60;assert(VaultEligible(ledge,true,true,false,false,false,0));
    wall.dist=12;ledge.actor.world.pos.z=-6;Point landing{};
    assert(VaultDestination(ledge,{0,0,0},11,landing));
    assert(landing.x==0 && landing.y==60 && landing.z==27);
    assert(VaultDestination(ledge,{0,0,0},11,landing,5));
    assert(landing.x==0 && landing.y==60 && landing.z==17);
    assert(VaultDestination(ledge,{0,0,0},11,landing,10) && landing.z==22);
    assert(!VaultDestination(ledge,{0,0,0},11,landing,0));
    assert(!VaultDestination(ledge,{0,0,0},11,landing,NAN));
    assert(!VaultDestination(ledge,{0,0,13},11,landing)); // Inside the wall.
    assert(!VaultDestination(ledge,{0,0,-30},11,landing)); // Stale contact.
    assert(VaultDestination(ledge,{0,-4,0},11,landing));
    ledge.yDistToLedge=71;
    assert(!VaultDestination(ledge,{0,-4,0},11,landing)); // Respect reach from Steve's feet.
    ledge.ledgeClimbType=0;assert(!VaultEligible(ledge,true,true,false,false,false,0));
    ledge.ledgeClimbType=4;ledge.yDistToLedge=NAN;assert(!VaultEligible(ledge,true,true,false,false,false,0));
    for(float reach:{71.f,111.f}) {
        age.unk_0C=reach;ledge.yDistToLedge=reach;ledge.ledgeClimbType=4;
        assert(VaultEligible(ledge,true,true,false,false,false,0));
        assert(!VaultEligible(ledge,true,false,false,false,false,0));
        ledge.yDistToLedge=reach+0.01f;
        assert(!VaultEligible(ledge,true,true,false,false,false,0));
    }
    // Real input race: Shift and Space arrive before Minecraft publishes crouch.
    VaultJumpInput jump;jump.Begin(100);jump.Release(false);
    assert(jump.waiting && jump.captured); // A short tap remains pending.
    assert(jump.Tick(150,true,false)==VaultJumpInput::Poll::None);
    assert(jump.Tick(155,true,true)==VaultJumpInput::Poll::Attempt);
    jump.Accept();assert(jump.captured && !jump.waiting);
    assert(jump.Tick(156,true,true)==VaultJumpInput::Poll::None); // One attempt only.
    jump.Release(true);assert(jump.captured);jump.Release(false);assert(!jump.captured);
    jump.Begin(200);assert(jump.Tick(379,true,false)==VaultJumpInput::Poll::None);
    assert(jump.Tick(380,true,false)==VaultJumpInput::Poll::Jump && !jump.captured);
    assert(jump.Tick(381,true,true)==VaultJumpInput::Poll::None); // One fallback only.
    jump.Begin(400);assert(jump.Tick(420,false,true)==VaultJumpInput::Poll::Cancel);
    assert(!jump.waiting && jump.captured); // Never replay across focus/scene/menu changes.
    jump.Release(true);assert(jump.captured);jump.Release(false);assert(!jump.captured);
    jump.Begin(500);assert(jump.Tick(520,true,true)==VaultJumpInput::Poll::Attempt);
    jump.Reject();assert(!jump.captured && !jump.waiting); // Obstructed landing permits ordinary jump.
    NativeVault vault;vault.Begin({0,0,0},{0,60,30},0,10,1);
    for(int i=0;i<=100;i++) {
        auto p=vault.At(i/100.);
        assert(p.y>=0 && p.y<=62 && p.z>=0 && p.z<=30);
        if(p.z>0 && p.z<30)assert(p.y>=60); // No diagonal clipping through the ledge.
        if(i<=48)assert(p.z==0);
    }
    auto end=vault.At(1);assert(end.y==60 && end.z==30);
    vault.Advance(NAN);assert(vault.elapsed==0);vault.Advance(-1);assert(vault.elapsed==0);
    vault.Advance(1);assert(vault.Finished());vault.Reset();assert(!vault.active);
    std::cout<<"PASS: shared hearts, concurrent changes, fractional damage, save isolation, death, shield reflection orientation retained web/fall impacts, crawl/grab control handoff, push/pull input, live carried Cucco ownership, equipped Hover Boots support validation, vault age/pose/facing eligibility, crouch acknowledgement/short tap/fallback/cancellation and ledge-clear lift/across/settle path\n";
}
