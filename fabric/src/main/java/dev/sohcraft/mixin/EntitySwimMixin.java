package dev.sohcraft.mixin;

import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import dev.sohcraft.world.SkyWater;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.material.FluidState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.*;

/** Sprint-swimming starts in SoH's water too (see {@link SkyWater}). */
@Mixin(Entity.class)
public abstract class EntitySwimMixin {
    @Inject(method="updateSwimming",at=@At("HEAD"),cancellable=true)
    private void sohcraft$ironBootsStand(CallbackInfo ci) {
        if((Object)this instanceof net.minecraft.world.entity.player.Player p&&dev.sohcraft.player.ZeldaBoots.ironWater(p)) {
            p.setSwimming(false);ci.cancel();
        }
    }
    @Inject(method="isPushedByFluid",at=@At("HEAD"),cancellable=true)
    private void sohcraft$ironBootsCurrent(CallbackInfoReturnable<Boolean> ci) {
        if((Object)this instanceof net.minecraft.world.entity.player.Player p&&dev.sohcraft.player.ZeldaBoots.equipped(p)==dev.sohcraft.player.BootsMotion.IRON)
            ci.setReturnValue(false);
    }
	@WrapOperation(
		method = "updateSwimming",
		at = @At(value = "INVOKE", target = "Lnet/minecraft/world/level/Level;getFluidState(Lnet/minecraft/core/BlockPos;)Lnet/minecraft/world/level/material/FluidState;")
	)
	private FluidState sohcraft$swimInSoHWater(Level level, BlockPos pos, Operation<FluidState> original) {
		FluidState state = original.call(level, pos);
		if (state.isEmpty() && SkyWater.active()) {
			FluidState water = SkyWater.fluidAt(level, pos);
			if (water != null) {
				return water;
			}
		}
		return state;
	}
}
