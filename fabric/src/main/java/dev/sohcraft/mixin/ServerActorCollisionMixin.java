package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import dev.sohcraft.world.NativeActorCollision;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import net.minecraft.world.entity.MoverType;

@Mixin(Entity.class)
public abstract class ServerActorCollisionMixin {
    // Minecraft physics must not add walking, gravity or mob shoves to Zelda's
    // authoritative frozen/knocked-back position. Both client and host use this.
    @Inject(method="move",at=@At("HEAD"),cancellable=true)
    private void sohcraft$enemyMotion(MoverType type,Vec3 movement,CallbackInfo ci) {
        if((Object)this instanceof net.minecraft.world.entity.player.Player player) {
            var mounted=dev.sohcraft.net.PlayerBridge.sky(player);
            // PLAYER is the server applying an accepted client movement packet.
            // Let it reach that position; only Minecraft simulation is suppressed.
            if(type!=MoverType.PLAYER&&mounted!=null&&mounted.inGame()&&!mounted.loading()&&mounted.nativeMotion()) {
                player.setDeltaMovement(Vec3.ZERO);player.resetFallDistance();ci.cancel();return;
            }
        }
        if((Object)this instanceof net.minecraft.world.entity.player.Player player && SkyLink.active()
            && (!(player instanceof ServerPlayer sp)||SkyNet.isHost(sp))) {
            var sky=new SkyLink.SkyState();
            if(SkyLink.readSkyState(sky)&&sky.inGame()&&!sky.loading()&&sky.nativePlayer()&&sky.enemyMovement()) {
                player.setDeltaMovement(Vec3.ZERO);player.resetFallDistance();ci.cancel();
            }
        }
    }
    @Inject(method="collide",at=@At("RETURN"),cancellable=true)
    private void sohcraft$nativeActorBodies(Vec3 movement,CallbackInfoReturnable<Vec3> cir) {
        if((Object)this instanceof ServerPlayer player && !player.noPhysics && SkyLink.active() && SkyNet.isHost(player)) {
            var sky=new SkyLink.SkyState();
            if(SkyLink.readSkyState(sky) && sky.inGame() && !sky.nativePlayer() && !sky.loading())
                cir.setReturnValue(NativeActorCollision.clip(player,dev.sohcraft.world.SkyEntityCollider.collide(player,cir.getReturnValue())));
        }
    }
}
