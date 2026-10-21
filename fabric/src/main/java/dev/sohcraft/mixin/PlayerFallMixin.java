package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Zelda applies its own landing thresholds, floor exemptions and damage modifiers. */
@Mixin(Player.class)
public abstract class PlayerFallMixin {
    @Inject(method="causeFallDamage",at=@At("HEAD"),cancellable=true)
    private void sohcraft$nativeFallDamage(double distance,float multiplier,DamageSource source,CallbackInfoReturnable<Boolean> result) {
        Player player=(Player)(Object)this;
        var sky=dev.sohcraft.net.PlayerBridge.sky(player);
        if (sky!=null && sky.inGame() && sky.healthSession!=0) result.setReturnValue(false);
    }
}
