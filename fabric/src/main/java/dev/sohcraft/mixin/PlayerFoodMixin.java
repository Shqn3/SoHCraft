package dev.sohcraft.mixin;

import dev.sohcraft.combat.SharedHealth;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.food.FoodData;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(FoodData.class)
public abstract class PlayerFoodMixin {
    @Shadow private float exhaustionLevel;
    @Shadow private int tickTimer;

    @Inject(method = "tick", at = @At("HEAD"), cancellable = true)
    private void sohcraft$fullFood(ServerPlayer player, CallbackInfo ci) {
        if (!SharedHealth.linked(player)) return;
        var food = (FoodData)(Object)this;
        food.setFoodLevel(20);
        food.setSaturation(20);
        exhaustionLevel = 0;
        tickTimer = 0;
        // Full hunger must not turn into vanilla natural regeneration.
        ci.cancel();
    }
}
