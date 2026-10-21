package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import dev.sohcraft.world.SkyCollision;
import dev.sohcraft.world.SkyEntityCollider;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.AABB;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;

/**
 * Keep vanilla sneak edge reduction, adding the same native footprint used by smooth physics
 * to its support query. Real Minecraft blocks still use vanilla collision shapes.
 */
@Mixin(Player.class)
public abstract class PlayerEdgeMixin {
	@WrapOperation(method="canFallAtLeast",at=@At(value="INVOKE",
        target="Lnet/minecraft/world/level/Level;noCollision(Lnet/minecraft/world/entity/Entity;Lnet/minecraft/world/phys/AABB;)Z"))
	private boolean sohcraft$nativeSupport(Level level,Entity entity,AABB below,Operation<Boolean> original) {
        boolean empty=original.call(level,entity,below);
        return empty && !(SkyLink.active() && SkyCollision.usesSmoothCollider(entity)
            && SkyEntityCollider.supports(below));
	}
}
