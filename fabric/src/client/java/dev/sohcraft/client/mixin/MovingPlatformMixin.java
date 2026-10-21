package dev.sohcraft.client.mixin;

import dev.sohcraft.client.MovingPlatformRider;
import net.minecraft.client.player.LocalPlayer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(LocalPlayer.class)
public abstract class MovingPlatformMixin {
    @Unique private final MovingPlatformRider sohcraft$platformRider=new MovingPlatformRider();
    @Inject(method="tick",at=@At("HEAD"))
    private void sohcraft$carryPlatform(CallbackInfo ci) {sohcraft$platformRider.beforeTick((LocalPlayer)(Object)this);}
    @Inject(method="tick",at=@At("TAIL"))
    private void sohcraft$capturePlatform(CallbackInfo ci) {sohcraft$platformRider.afterTick((LocalPlayer)(Object)this);}
}
