package dev.sohcraft.client.mixin;

import dev.sohcraft.client.MirrorWorld;
import net.minecraft.client.gui.screens.ConnectScreen;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ConnectScreen.class)
public abstract class ConnectScreenMixin {
    @Inject(method = "connect", at = @At("HEAD"))
    private void sohcraft$retainLoginScreen(CallbackInfo ci) {
        MirrorWorld.connectionStarted((ConnectScreen) (Object) this);
    }
}
