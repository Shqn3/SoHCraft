package dev.sohcraft.client.mixin;

import com.mojang.blaze3d.platform.FramerateLimitTracker;
import dev.sohcraft.client.SkyClient;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** SkyClient.paceFrame() locks us to SoH's frame rate; don't let MC throttle on its own. */
@Mixin(FramerateLimitTracker.class)
public abstract class FramerateLimitTrackerMixin {
	@Inject(method = "getFramerateLimit", at = @At("HEAD"), cancellable = true)
	private void sohcraft$unlimited(CallbackInfoReturnable<Integer> cir) {
		if (SkyClient.linked()) {
			cir.setReturnValue(Integer.MAX_VALUE);
		}
	}
}
