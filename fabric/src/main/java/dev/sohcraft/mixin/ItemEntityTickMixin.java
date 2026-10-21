package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.SkyCollision;
import net.minecraft.world.entity.item.ItemEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** A scene transition must not let items fall while its collision is being replaced. */
@Mixin(ItemEntity.class)
public abstract class ItemEntityTickMixin {
	@Unique
	private final SkyLink.SkyState sohcraft$terrainState = new SkyLink.SkyState();

	@Inject(method = "tick", at = @At("HEAD"), cancellable = true)
	private void sohcraft$waitForTerrain(CallbackInfo ci) {
		if (!SkyLink.active() || !SkyLink.readSkyState(sohcraft$terrainState)) {
			return;
		}
		ItemEntity item = (ItemEntity) (Object) this;
		if (!sohcraft$terrainState.inGame() || sohcraft$terrainState.loading()
			|| !SkyCollision.itemTerrainReady(sohcraft$terrainState.collisionEpoch, item.getBlockX(), item.getBlockY(), item.getBlockZ())) {
			ci.cancel();
		}
	}
}
