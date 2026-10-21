package dev.sohcraft.tests.mixins;
import dev.sohcraft.tests.ChatJoinProbe;
import net.minecraft.client.gui.Gui;
import net.minecraft.client.gui.screens.Screen;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
@Mixin(Gui.class)
public class GuiTrace {
    @Inject(method="setScreen", at=@At("TAIL"))
    private void displace(Screen next, CallbackInfo ci) {
        if (next instanceof net.minecraft.client.gui.screens.ConnectScreen) ChatJoinProbe.displaceScreen();
    }
    @Inject(method="setScreen", at=@At("HEAD"))
    private void trace(Screen next, CallbackInfo ci) {
        if (!ChatJoinProbe.tracing) return;
        ChatJoinProbe.log("SCREEN " + (next == null ? "null" : next.getClass().getSimpleName()));
        for (var frame : Thread.currentThread().getStackTrace()) {
            if (frame.getClassName().startsWith("dev.sohcraft") || frame.getClassName().startsWith("net.minecraft")) ChatJoinProbe.log("  " + frame);
        }
    }
}
