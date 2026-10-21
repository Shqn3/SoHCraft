package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import dev.sohcraft.world.SkyCollision;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

@Mixin(LivingEntity.class)
public abstract class PlayerClimbMixin {
    @Inject(method="onClimbable",at=@At("RETURN"),cancellable=true)
    private void sohcraft$nativeClimbing(CallbackInfoReturnable<Boolean> result) {
        if (result.getReturnValue() || !((Object)this instanceof Player player) || !SkyLink.active()) return;
        if (player instanceof ServerPlayer server && !SkyNet.isHost(server)) return;
        var sky=new SkyLink.SkyState();
        if (SkyLink.readSkyState(sky) && sky.inGame() && !sky.loading() && !sky.nativePlayer()
            && SkyCollision.touchesClimbable(player)) result.setReturnValue(true);
    }
}
