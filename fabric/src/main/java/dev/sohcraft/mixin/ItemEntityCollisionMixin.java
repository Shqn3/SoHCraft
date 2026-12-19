package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.SkyEntityCollider;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.item.ItemEntity;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Both server and client keep dropped items, Minecraft mobs and lit TNT on Zelda terrain. */
@Mixin(Entity.class)
public abstract class ItemEntityCollisionMixin {
	@Inject(method = "collide", at = @At("RETURN"), cancellable = true)
	private void sohcraft$itemTerrain(Vec3 movement, CallbackInfoReturnable<Vec3> cir) {
		Entity entity=(Entity)(Object)this;
		if ((entity instanceof ItemEntity || entity instanceof net.minecraft.world.entity.Mob
                || entity instanceof net.minecraft.world.entity.item.PrimedTnt)
            && SkyLink.active() && !entity.noPhysics) {
			cir.setReturnValue(SkyEntityCollider.collide(entity, cir.getReturnValue()));
		}
	}
}
