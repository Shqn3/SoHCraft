package dev.sohcraft.tests;

import dev.sohcraft.combat.*;
import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.lang.reflect.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.entity.*;
import net.minecraft.world.item.*;
import net.minecraft.world.phys.*;
import net.minecraft.network.syncher.EntityDataAccessor;

/** Isolated test mod: real Minecraft projectile damage and client/server movement. */
public class EnemyProbe implements ClientModInitializer {
    private final Set<Integer> phases=new HashSet<>();
    private int ticks;
    private static synchronized void check(boolean ok,String label) {
        try {Files.writeString(Path.of("sohcraft-enemy-probe.log"),(ok?"PASS ":"FAIL ")+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    private static void movement(Entity player,int phase,String side) {
        Vec3 before=player.position();player.setDeltaMovement(0.3,0.2,0.4);
        player.move(MoverType.SELF,new Vec3(0.3,0.2,0.4));
        check(phase==4?player.position().distanceTo(before)>0.1:player.position().distanceTo(before)<0.00001,
            side+" "+(phase==4?"movement restored":"native freeze/knockback prevents extra Minecraft movement")+" phase "+phase);
        if(phase!=4)check(player.getDeltaMovement().length()<0.00001,side+" native motion clears vanilla velocity phase "+phase);
        player.setPos(before);player.setDeltaMovement(Vec3.ZERO);
    }
    @SuppressWarnings("unchecked") private static int mode(ZeldaArrow arrow)throws Exception {
        Field f=ZeldaArrow.class.getDeclaredField("MODE");f.setAccessible(true);
        return arrow.getEntityData().get((EntityDataAccessor<Integer>)f.get(null));
    }
    private static void hit(ZeldaArrow arrow,Entity target)throws Exception {
        Method m=ZeldaArrow.class.getDeclaredMethod("onHitEntity",EntityHitResult.class);m.setAccessible(true);
        m.invoke(arrow,new EntityHitResult(target,target.getBoundingBox().getCenter()));
    }
    private static void hooks(net.minecraft.server.level.ServerPlayer player)throws Exception {
        var level=player.level();var target=SkyCombat.proxy(77);
        if(target==null){check(false,"native target spawned");return;}
        player.setPos(1000,20,995);
        Field immunity=Entity.class.getDeclaredField("invulnerableTime");immunity.setAccessible(true);
        for(int kind:new int[]{10,11}) {
            // Vanilla rejects repeat equal damage within the same game tick.
            // Give each weapon a fresh target so that rejection cannot mask routing.
            target=new SoHActorEntity(SkyCombat.SOH_ACTOR,level);target.setFormId(77);target.setPos(1000,20,1000);
            immunity.setInt(target,0);target.setActorFlags(Proto.ACTOR_ATTACKABLE|Proto.ACTOR_HOOKABLE|Proto.ACTOR_HOSTILE);
            var hook=new ZeldaArrow(level,player,new ItemStack(ZeldaItems.ITEMS.get(kind)),kind);
            hit(hook,target);var damage=target.takeHit();
            check(mode(hook)==1 && damage!=null && damage[0]>0,"Gold Skulltula hookable hurtbox takes hook "+kind+" impact and returns without player latch");
            player.setDeltaMovement(Vec3.ZERO);hook.tick();
            check(player.getDeltaMovement().length()==0,"hook "+kind+" cannot pull player toward Gold Skulltula");hook.discard();
            immunity.setInt(target,0);target.setActorFlags(Proto.ACTOR_ATTACKABLE|Proto.ACTOR_HOOKABLE|Proto.ACTOR_HOOK_PULLS_PLAYER);
            hook=new ZeldaArrow(level,player,new ItemStack(ZeldaItems.ITEMS.get(kind)),kind);hit(hook,target);
            player.setDeltaMovement(Vec3.ZERO);hook.tick();
            check(mode(hook)==2 && player.getDeltaMovement().length()>0,"original pull-player actor remains hookable with hook "+kind);hook.discard();
            target.discard();
        }
        var zombie=net.minecraft.world.entity.EntityTypes.ZOMBIE.create(level,EntitySpawnReason.COMMAND);zombie.setPos(1000,20,1000);zombie.setNoAi(true);level.addFreshEntity(zombie);
        var hook=new ZeldaArrow(level,player,new ItemStack(ZeldaItems.ITEMS.get(10)),10);hit(hook,zombie);
        check(mode(hook)==1 && zombie.getHealth()<zombie.getMaxHealth(),"ordinary Minecraft mob receives hook damage without granting a player tether");hook.discard();zombie.discard();
        hook=new ZeldaArrow(level,player,new ItemStack(ZeldaItems.ITEMS.get(10)),10);
        var pos=new net.minecraft.core.BlockPos(1000,20,1004);level.setBlockAndUpdate(pos,net.minecraft.world.level.block.Blocks.STONE.defaultBlockState());
        Method block=ZeldaArrow.class.getDeclaredMethod("onHitBlock",BlockHitResult.class);block.setAccessible(true);
        block.invoke(hook,new BlockHitResult(new Vec3(1000,20.8,1004),net.minecraft.core.Direction.NORTH,pos,false));
        check(mode(hook)==2,"placed Minecraft block retains hookshot surface latch");hook.discard();level.removeBlock(pos,false);
        player.setDeltaMovement(Vec3.ZERO);target.setActorFlags(Proto.ACTOR_ATTACKABLE|Proto.ACTOR_HOOKABLE);
    }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            var inv=InventorySnapshot.read();if(mc.player==null||mc.getSingleplayerServer()==null||inv==null||++ticks<70)return;
            int phase=inv.revision();if(phases.contains(phase)||phase>4)return;
            var sky=new SkyLink.SkyState();if(!SkyLink.readSkyState(sky)||sky.loading())return;
            if(phase==1 && mc.level.getEntitiesOfClass(SoHActorEntity.class,mc.player.getBoundingBox().inflate(20)).isEmpty())return;
            if(phase==2||phase==3) {
                if(!sky.enemyMovement()||!sky.nativePlayer())return;
                check(!sky.nativeCamera(),"enemy motion retains Minecraft camera phase "+phase);
            }
            phases.add(phase);if(phase>1)movement(mc.player,phase,"client");
            var uuid=mc.player.getUUID();var server=mc.getSingleplayerServer();
            server.execute(()->{
                try {var sp=server.getPlayerList().getPlayer(uuid);if(phase==1)hooks(sp);else movement(sp,phase,"server");
                    check(true,"completed phase "+phase);
                }catch(Exception e){check(false,"phase "+phase+" exception "+e);}
            });
        });
    }
}
