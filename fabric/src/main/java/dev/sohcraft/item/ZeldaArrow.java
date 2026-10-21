package dev.sohcraft.item;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import net.minecraft.core.Registry;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.syncher.*;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.world.entity.*;
import net.minecraft.world.entity.projectile.arrow.AbstractArrow;
import net.minecraft.world.item.*;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.*;

/** Arrow simulation belongs to Minecraft. Damage tables and puzzle impacts retain their original OoT weapon type. */
public final class ZeldaArrow extends AbstractArrow {
    public static final ResourceKey<EntityType<?>> KEY=ResourceKey.create(Registries.ENTITY_TYPE,Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"zelda_arrow"));
    public static final EntityType<ZeldaArrow> TYPE=Registry.register(BuiltInRegistries.ENTITY_TYPE,KEY,
        EntityType.Builder.<ZeldaArrow>of(ZeldaArrow::new,MobCategory.MISC).sized(0.5f,0.5f).clientTrackingRange(10).updateInterval(1).noSave().noSummon().noLootTable().build(KEY));
    private static final EntityDataAccessor<Integer> KIND=SynchedEntityData.defineId(ZeldaArrow.class,EntityDataSerializers.INT);
    private static final EntityDataAccessor<Integer> MODE=SynchedEntityData.defineId(ZeldaArrow.class,EntityDataSerializers.INT);
    private Entity attached;
    private Vec3 launch;
    private int collisionEpoch=-1;
    private boolean nativeImpact;
    public ZeldaArrow(EntityType<? extends ZeldaArrow> type,Level level){super(type,level);pickup=AbstractArrow.Pickup.DISALLOWED;}
    public ZeldaArrow(ServerLevel level,LivingEntity owner,ItemStack weapon,int kind) {
        super(TYPE,owner,level,new ItemStack(Items.ARROW),weapon);pickup=AbstractArrow.Pickup.DISALLOWED;entityData.set(KIND,kind);
        launch=position();if(tool())setNoGravity(true);
        // Vanilla's weapon component/enchantment processing happens on projectile spawn.
        if(kind==4||kind==0x38)setRemainingFireTicks(100);
    }
    @Override protected void defineSynchedData(SynchedEntityData.Builder builder){super.defineSynchedData(builder);builder.define(KIND,3);builder.define(MODE,0);}
    public int itemId(){return entityData.get(KIND);}
    @Override protected ItemStack getDefaultPickupItem(){return new ItemStack(Items.ARROW);}
    public boolean tool(){return itemId()==10||itemId()==11||itemId()==14;}
    public void recall(){entityData.set(MODE,1);attached=null;setDeltaMovement(Vec3.ZERO);}
    @Override protected double getDefaultGravity(){return tool()?0:super.getDefaultGravity();}
    @Override protected float getAirDrag(){return tool()?1:super.getAirDrag();}
    @Override protected boolean canHitEntity(Entity entity){return (!tool()||entityData.get(MODE)==0)&&super.canHitEntity(entity);}
    @Override public ItemStack getWeaponItem(){return new ItemStack(ZeldaItems.ITEMS.get(itemId()));}
    @Override protected void onHitBlock(BlockHitResult hit) {
        if(level().isClientSide() && hit instanceof dev.sohcraft.world.SkyClip.SoHHitResult nativeHit
            && getOwner() instanceof net.minecraft.world.entity.player.Player player && player.isLocalPlayer()) {
            // The guest owns these triangles. Its server must never clip against the host's scene.
            dev.sohcraft.net.PlayerBridge.reportSurface(this,player,hit.getLocation(),nativeHit.hit.tri().hookable);
        }
        if(!level().isClientSide()) {
            Vec3 p=hit.getLocation();if(getOwner() instanceof net.minecraft.world.entity.player.Player player)dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_ZELDA_IMPACT,0,(float)p.x,(float)p.y,(float)p.z,1,Proto.HIT_PROJECTILE|Proto.HIT_ZELDA,itemId());
            if(tool()) {
                boolean latch=itemId()!=14&&(hit instanceof dev.sohcraft.world.SkyClip.SoHHitResult nativeHit?nativeHit.hit.tri().hookable:!level().getBlockState(hit.getBlockPos()).isAir());
                setPos(p);setDeltaMovement(Vec3.ZERO);entityData.set(MODE,latch?2:1);return;
            }
        }
        if(tool())return;
        super.onHitBlock(hit);if(itemId()==6)discard();
    }
    public void nativeSurface(Vec3 point,boolean hookable) {
        if(nativeImpact||level().isClientSide())return;
        nativeImpact=true;
        var hit=new BlockHitResult(point,net.minecraft.core.Direction.UP,net.minecraft.core.BlockPos.containing(point),false);
        onHitBlock(hit);
        if(tool()){
            setPos(point);setDeltaMovement(Vec3.ZERO);
            entityData.set(MODE,itemId()!=14&&hookable?2:1);
        }
    }
    @Override protected void onHitEntity(EntityHitResult hit){
        if(tool()) {
            if(!level().isClientSide()&&level() instanceof ServerLevel server) {
                Entity target=hit.getEntity();target.hurtServer(server,damageSources().arrow(this,getOwner()),itemId()==14?2:1);
                if(itemId()!=14 && (target instanceof dev.sohcraft.combat.SoHActorEntity nativeActor && nativeActor.hookPullsPlayer())) {
                    attached=target;entityData.set(MODE,2);setPos(hit.getLocation());setDeltaMovement(Vec3.ZERO);
                }else recall();
            }
            return;
        }
        super.onHitEntity(hit);if(itemId()==6)discard();
    }
    @Override protected void doPostHurtEffects(LivingEntity target) {
        super.doPostHurtEffects(target);
        if(itemId()==12||itemId()==0x39)target.addEffect(new net.minecraft.world.effect.MobEffectInstance(net.minecraft.world.effect.MobEffects.SLOWNESS,100,3),getOwner());
    }
    @Override public void tick(){
        if(getOwner() instanceof net.minecraft.world.entity.player.Player player) {
            var state=dev.sohcraft.net.PlayerBridge.sky(player);
            if(state!=null&&state.inGame()) {
                if(collisionEpoch==-1)collisionEpoch=state.collisionEpoch;
                else if(collisionEpoch!=state.collisionEpoch){discard();return;}
                if(state.menuOpen()||state.loading()||state.nativePlayer())return;
            }
        }
        if(tool()) {
            Entity owner=getOwner();if(owner==null||!owner.isAlive()){discard();return;}
            int mode=entityData.get(MODE);
            if(mode==2) {
                baseTick();if(attached!=null){if(!attached.isAlive()){recall();return;}setPos(attached.getBoundingBox().getCenter());}
                Vec3 toward=position().subtract(owner.position().add(0,0.8,0));double distance=toward.length();
                if(distance<1||tickCount>160){if(!level().isClientSide())discard();return;}
                if(owner instanceof net.minecraft.world.entity.player.Player player){player.resetFallDistance();player.setDeltaMovement(toward.normalize().scale(Math.min(0.7,distance*0.25)));player.needsSync=true;}
                return;
            }
            if(!level().isClientSide()&&mode==0 && (tickCount>50 || launch!=null&&position().distanceTo(launch)>(itemId()==11?26:itemId()==10?13:11)))recall();
            if(entityData.get(MODE)==1) {
                Vec3 delta=owner.position().add(0,1,0).subtract(position());
                if(delta.length()<1){if(!level().isClientSide())discard();return;}
                setDeltaMovement(delta.normalize().scale(itemId()==14?1.1:2.5));setNoPhysics(true);
            }
        }
        super.tick();if(tickCount>1200)discard();
    }
}
