package dev.sohcraft.mixin;
import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import dev.sohcraft.player.*;
import net.minecraft.tags.TagKey;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.material.Fluid;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.*;

/** Heavy boots retain real collision, sinking and bottom walking instead of vanilla swimming. */
@Mixin(LivingEntity.class)
public abstract class PlayerBootsMixin {
    @Inject(method="travelInWater",at=@At("HEAD"),cancellable=true)
    private void sohcraft$ironWater(Vec3 input,double gravity,boolean falling,double startY,CallbackInfo ci) {
        if(!((Object)this instanceof Player p)||!ZeldaBoots.ironWater(p))return;
        p.setSwimming(false);p.setSprinting(false);
        var v=p.getDeltaMovement();
        p.setDeltaMovement(v.x,BootsMotion.sink(v.y),v.z);
        p.moveRelative(.05f,new Vec3(input.x,0,input.z));
        p.move(MoverType.SELF,p.getDeltaMovement());
        v=p.getDeltaMovement();p.setDeltaMovement(v.x*.6,p.onGround()?0:v.y,v.z*.6);
        p.resetFallDistance();ci.cancel();
    }
    @Inject(method="jumpInLiquid",at=@At("HEAD"),cancellable=true)
    private void sohcraft$noIronSwimming(TagKey<Fluid> fluid,CallbackInfo ci) {
        if((Object)this instanceof Player p&&ZeldaBoots.ironWater(p))ci.cancel();
    }
    @Inject(method="jumpFromGround",at=@At("HEAD"),cancellable=true)
    private void sohcraft$noIronWaterJump(CallbackInfo ci) {
        if((Object)this instanceof Player p&&ZeldaBoots.ironWater(p))ci.cancel();
    }
    @Inject(method="getFrictionInfluencedSpeed",at=@At("RETURN"),cancellable=true)
    private void sohcraft$heavyWalking(float friction,CallbackInfoReturnable<Float> ci) {
        if((Object)this instanceof Player p&&ZeldaBoots.equipped(p)==BootsMotion.IRON)
            ci.setReturnValue(ci.getReturnValueF()*.5f);
    }
    @WrapOperation(method="travelInAir",at=@At(value="INVOKE",target="Lnet/minecraft/world/level/block/Block;getFriction()F"))
    private float sohcraft$hoverSlipperiness(Block block,Operation<Float> original) {
        return (Object)this instanceof Player p&&ZeldaBoots.equipped(p)==BootsMotion.HOVER?.98f:original.call(block);
    }
}
