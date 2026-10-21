package dev.sohcraft.mixin;

import dev.sohcraft.world.SkyClip;
import net.minecraft.world.entity.projectile.Projectile;
import net.minecraft.world.entity.projectile.ProjectileDeflection;
import net.minecraft.world.phys.HitResult;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Minecraft ignores projectile hits on air, and to Minecraft a SoH wall is air. Treat a hit on
 * SoH geometry as a real hit: arrows stick in it, snowballs and eggs break on it.
 */
@Mixin(Projectile.class)
public abstract class ProjectileMixin {
    @Inject(method="canHitEntity",at=@At("HEAD"),cancellable=true)
    private void sohcraft$ownActor(net.minecraft.world.entity.Entity target,CallbackInfoReturnable<Boolean> result){
        if(target instanceof dev.sohcraft.combat.SoHActorEntity actor && !actor.ownedBy(((Projectile)(Object)this).getOwner()))result.setReturnValue(false);
    }
    @Shadow
	protected abstract void onHit(HitResult hitResult);

	@Inject(method = "hitTargetOrDeflectSelf", at = @At("HEAD"), cancellable = true)
	private void sohcraft$hitSoH(HitResult hitResult, CallbackInfoReturnable<ProjectileDeflection> cir) {
		if (hitResult instanceof SkyClip.SoHHitResult) {
			this.onHit(hitResult);
			cir.setReturnValue(ProjectileDeflection.NONE);
		}
	}
}
