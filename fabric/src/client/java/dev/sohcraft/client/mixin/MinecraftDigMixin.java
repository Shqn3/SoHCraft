package dev.sohcraft.client.mixin;

import dev.sohcraft.client.SkyDigClient;
import net.minecraft.client.Minecraft;
import net.minecraft.network.protocol.game.ServerboundPunchPacket;
import net.minecraft.world.InteractionHand;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Attacking SoH's geometry digs into it (SkyDigClient). */
@Mixin(Minecraft.class)
public abstract class MinecraftDigMixin {
	@Inject(method = "startAttack", at = @At("HEAD"), cancellable = true)
	private void sohcraft$digStart(CallbackInfoReturnable<Boolean> cir) {
		Minecraft minecraft = (Minecraft) (Object) this;
		if (SkyDigClient.attack(minecraft)) {
			// A swing, not a miss: no miss cooldown before mining the block that appears.
			sohcraft$swing(minecraft);
			cir.setReturnValue(true);
		}
	}

	@Inject(method = "continueAttack", at = @At("HEAD"))
	private void sohcraft$digHold(boolean down, CallbackInfo ci) {
		Minecraft minecraft = (Minecraft) (Object) this;
		if (down && SkyDigClient.attack(minecraft)) {
			// Zelda surfaces occupy air cells, so vanilla's block branch skips its swing.
			sohcraft$swing(minecraft);
		}
	}

	@Unique
	private static void sohcraft$swing(Minecraft minecraft) {
		var held = minecraft.player.getItemInHand(InteractionHand.MAIN_HAND);
		minecraft.player.swing(InteractionHand.MAIN_HAND, held.getAttackAnimation(), false);
		// Match 26.3's startAttack/continueAttack so the server and other players animate too.
		minecraft.player.connection.send(ServerboundPunchPacket.INSTANCE);
	}
}
