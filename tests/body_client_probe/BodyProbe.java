package dev.sohcraft.tests;

import dev.sohcraft.combat.SkyCombat;
import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.NativeActorCollision;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;

/** Test-only: exercises the real player's Entity.move with client and server mixins loaded. */
public class BodyProbe implements ClientModInitializer {
    private int wait;
    private final Set<Integer> phases=new HashSet<>();
    private static synchronized void report(String text) {
        try {Files.writeString(Path.of("sohcraft-body-probe.log"),text+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    private static void check(boolean ok,String label) {report((ok?"PASS ":"FAIL ")+label);}
    private static void move(Entity player,double x,double z,double dx,double dz) {
        player.setPos(x,20,z);player.setDeltaMovement(Vec3.ZERO);player.setOnGround(true);player.noPhysics=false;
        player.move(MoverType.SELF,new Vec3(dx,0,dz));
    }
    private static void exercise(Entity player,String side,int phase) {
        double radius=player.getBbWidth()*0.5;
        if(phase<=2) {
            move(player,1000+1.125+radius+0.05,995,0,10);
            check(Math.abs(player.getZ()-1005)<0.001,side+" walks past Club Moblin in side passage phase "+phase);
            move(player,1000,995,0,10);
            check(Math.abs(player.getZ()-(1000-1.125-radius))<0.001,side+" stops at Club Moblin native radius phase "+phase);
            move(player,1001.2,1001.2,0.2,0);
            check(Math.abs(player.getX()-1001.4)<0.001 && Math.abs(player.getZ()-1001.2)<0.001,
                side+" passes square corner of oversized combat target phase "+phase);
        } else {
            move(player,1000,995,0,10);
            check(Math.abs(player.getZ()-1005)<0.001,side+" removed OC body restores passage");
        }
        player.setPos(1000,20,995);player.setDeltaMovement(Vec3.ZERO);
    }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            var inv=InventorySnapshot.read();
            if(mc.player==null || mc.getSingleplayerServer()==null || inv==null || ++wait<60 || phases.contains(inv.revision()))return;
            if(inv.revision()>3)return;
            if(inv.revision()<=2 && NativeActorCollision.bodies().size()!=1)return;
            int phase=inv.revision();
            // Wait for the scale change and the actual invisible weapon target to reach the client.
            double expected=dev.sohcraft.player.LinkPlayerScale.forAge(inv.age());
            if(Math.abs(mc.player.getScale()-expected)>0.001)return;
            var clientProxy=mc.level.getEntitiesOfClass(dev.sohcraft.combat.SoHActorEntity.class,mc.player.getBoundingBox().inflate(20));
            if(phase<=2 && clientProxy.isEmpty())return;
            phases.add(phase);
            if(phase<=2) {
                var proxy=clientProxy.getFirst();
                check(proxy.isPickable() && proxy.attackable() && proxy.hookable() && !proxy.canBeCollidedWith(mc.player),
                    "client keeps combat/hook target without square body phase "+phase);
                check(proxy.getBbWidth()>5.9,"client combat target exceeds OC body without blocking passage phase "+phase);
            }
            exercise(mc.player,"client",phase);
            mc.getSingleplayerServer().execute(()->{
                var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());
                if(sp==null){report("FAIL missing server player");return;}
                exercise(sp,"server",phase);
                if(phase<=2) {
                    var proxy=SkyCombat.proxy(77);
                    check(proxy!=null && proxy.isPickable() && !proxy.canBeCollidedWith(sp),"server weapon target remains attackable phase "+phase);
                    if(phase==1 && proxy!=null) {
                        proxy.hurtServer(sp.level(),sp.damageSources().playerAttack(sp),4);
                        var hit=proxy.takeHit();
                        check(hit!=null && hit[0]>0,"Minecraft melee still reaches native combat proxy");
                    }
                }
                report("DONE phase "+phase);
            });
        });
    }
}
