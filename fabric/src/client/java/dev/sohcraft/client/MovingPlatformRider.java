package dev.sohcraft.client;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.DynamicPlatforms;
import dev.sohcraft.world.PlatformMotion;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;

/** Client carries once; the server validates the resulting player packets against the same mesh. */
public final class MovingPlatformRider {
    private static int ridingId;
    public static int platformId() {return ridingId;}
    private LocalPlayer owner;
    private DynamicPlatforms.Snapshot previous;
    private DynamicPlatforms.Platform support;
    private Vec3 captured;
    public void clear() {ridingId=0;owner=null;previous=null;support=null;captured=null;}
    private boolean active(LocalPlayer player) {
        var sky=new SkyLink.SkyState();
        return SkyClient.linked() && !player.noPhysics && !player.getAbilities().flying && SkyLink.readSkyState(sky)
            && sky.inGame() && !sky.loading() && !sky.menuOpen() && !sky.nativePlayer();
    }
    public void beforeTick(LocalPlayer player) {
        if(!active(player) || owner!=player || support==null || !player.onGround() || player.getDeltaMovement().y>0.01) {clear();return;}
        var now=DynamicPlatforms.snapshot();
        if(now.generation()!=previous.generation() || now.world()!=previous.world() || now.epoch()!=previous.epoch()
            || player.position().distanceToSqr(captured)>1.0) {clear();return;}
        var next=now.find(support.id());
        if(next==null || (next.flags()&1)==0) {clear();return;}
        double[] delta=support.transform().carryTo(next.transform(),player.getX(),player.getY(),player.getZ());
        Vec3 carry=new Vec3(delta[0],delta[1],delta[2]);
        // Scene teleports are separate from continuous platform motion.
        if(carry.lengthSqr()>64) {clear();return;}
        if(carry.lengthSqr()>1e-14) {
            Vec3 velocity=player.getDeltaMovement();
            // Avoid crouch edge-backoff and the piston's per-tick distance limit. Other walls and blocks still collide.
            DynamicPlatforms.excluding(next.id(),()->player.move(MoverType.SHULKER,carry));
            player.setDeltaMovement(velocity);player.setOnGround(true);player.resetFallDistance();
        }
    }
    public void afterTick(LocalPlayer player) {
        if(!active(player) || !player.onGround() || player.getDeltaMovement().y>0.01) {clear();return;}
        var now=DynamicPlatforms.snapshot();
        DynamicPlatforms.Platform best=null;double distance=Double.POSITIVE_INFINITY;
        for(var p:now.platforms())if((p.flags()&1)!=0 && PlatformMotion.supported(p.triangles(),player.getX(),player.getY(),player.getZ(),true,player.getDeltaMovement().y)) {
            for(var t:p.triangles())if(t.walkable) {
                double y=t.heightAt(player.getX(),player.getZ()),d=Math.abs(y-player.getY());
                if(d<=0.15 && d<distance) {best=p;distance=d;}
            }
        }
        owner=player;previous=now;support=best;captured=player.position();ridingId=best==null?0:best.id();
    }
}
