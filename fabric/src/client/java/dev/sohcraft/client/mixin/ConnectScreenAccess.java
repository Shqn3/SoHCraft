package dev.sohcraft.client.mixin;

import net.minecraft.client.gui.screens.ConnectScreen;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

@Mixin(ConnectScreen.class)
public interface ConnectScreenAccess {
    @Accessor("aborted") boolean sohcraft$aborted();
}
