package dev.sohcraft.mixin;
import dev.sohcraft.net.PlayerBridge;
import dev.sohcraft.player.CuccoFlight;
import dev.sohcraft.player.*;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** Air equipment shares one vertical override so Hover Boots and carried Cuccos compose safely. */
@Mixin(LivingEntity.class)
public abstract class PlayerCuccoMixin implements BootsAccess {
    @Unique private final BootsMotion.Hover sohcraft$hover=new BootsMotion.Hover();
    @Unique private boolean sohcraft$hoverDescent;
    public boolean sohcraft$hovering(){return sohcraft$hover.active()&&(Object)this instanceof Player p&&
        !p.isInWater()&&!p.isInLava()&&ZeldaBoots.equipped(p)==BootsMotion.HOVER;}
    @Unique private boolean sohcraft$cuccoDescent;
    @Unique private double sohcraft$cuccoVelocity;
    @Inject(method="travel",at=@At("HEAD"))
    private void sohcraft$equipmentContext(Vec3 input,CallbackInfo ci) {
        if((Object)this instanceof Player p&&(p.isInWater()||p.isInLava()||ZeldaBoots.equipped(p)!=BootsMotion.HOVER))
            sohcraft$hover.reset();
    }
    @Inject(method="travelInAir",at=@At("HEAD"))
    private void sohcraft$beginCuccoDescent(Vec3 input,CallbackInfo ci) {
        sohcraft$cuccoDescent=false;
        sohcraft$hoverDescent=false;
        if(!((Object)this instanceof Player player))return;
        var sky=PlayerBridge.sky(player);var velocity=player.getDeltaMovement();
        boolean excluded=!player.isAlive()||player.isSpectator()||player.noPhysics||player.isPassenger()||
            player.getAbilities().flying||player.isFallFlying()||player.isInWater()||player.isInLava();
        if(sohcraft$hover.tick(!excluded&&ZeldaBoots.equipped(player)==BootsMotion.HOVER,
                player.onGround(),velocity.y,sky==null?0:sky.worldId,sky==null?0:sky.teleportSeq)) {
            sohcraft$hoverDescent=true;
            player.setDeltaMovement(velocity.x,0,velocity.z);player.resetFallDistance();return;
        }
        if(sky==null||!CuccoFlight.active(sky.flags,excluded,velocity.y))return;
        sohcraft$cuccoDescent=true;sohcraft$cuccoVelocity=CuccoFlight.descend(velocity.y);
        player.setDeltaMovement(velocity.x,sohcraft$cuccoVelocity,velocity.z);player.resetFallDistance();
    }
    @Inject(method="travelInAir",at=@At("TAIL"))
    private void sohcraft$finishCuccoDescent(Vec3 input,CallbackInfo ci) {
        if(sohcraft$hoverDescent) {
            Player player=(Player)(Object)this;var velocity=player.getDeltaMovement();
            if(velocity.y<=0)player.setDeltaMovement(velocity.x,0,velocity.z);
            player.resetFallDistance();sohcraft$hoverDescent=false;return;
        }
        if(!sohcraft$cuccoDescent)return;
        Player player=(Player)(Object)this;var velocity=player.getDeltaMovement();
        // Air travel applies vanilla gravity/drag after moving. Retain the native
        // descent velocity for the next tick, while keeping collisions and bounces.
        if(velocity.y<=0)player.setDeltaMovement(velocity.x,player.onGround()?0:sohcraft$cuccoVelocity,velocity.z);
        player.resetFallDistance();sohcraft$cuccoDescent=false;
    }
    @Inject(method="travelInFluid",at=@At("HEAD"))
    private void sohcraft$wetBoots(Vec3 input,CallbackInfo ci){sohcraft$hover.reset();}
}
