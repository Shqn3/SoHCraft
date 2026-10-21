package dev.sohcraft.mixin;

import dev.sohcraft.combat.SharedHealth;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.LivingEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** Keep Minecraft regeneration, food, potions and direct health gains out of Zelda's hearts. */
@Mixin(LivingEntity.class)
public abstract class PlayerHealingMixin {
    @Inject(method = "heal", at = @At("HEAD"), cancellable = true)
    private void sohcraft$zeldaHealing(float amount, CallbackInfo ci) {
        if ((Object)this instanceof ServerPlayer player && SharedHealth.blocksHealing(player) && amount > 0) ci.cancel();
    }

    @Inject(method = "setHealth", at = @At("HEAD"), cancellable = true)
    private void sohcraft$zeldaHealthGain(float health, CallbackInfo ci) {
        if ((Object)this instanceof ServerPlayer player && health > player.getHealth() && SharedHealth.blocksHealing(player)) ci.cancel();
    }
}
