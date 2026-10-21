package dev.sohcraft.mixin;
import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.SkyClip;
import net.minecraft.core.BlockPos;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.world.entity.*;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.SpawnEggItem;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;

@Mixin(SpawnEggItem.class)
public abstract class SpawnEggTerrainMixin {
    @WrapOperation(method="spawnMob",at=@At(value="INVOKE",target="Lnet/minecraft/world/entity/EntityType;spawn(Lnet/minecraft/server/level/ServerLevel;Lnet/minecraft/world/item/ItemStack;Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/core/BlockPos;Lnet/minecraft/world/entity/EntitySpawnReason;ZZ)Lnet/minecraft/world/entity/Entity;"))
    private static Entity sohcraft$placeAboveTerrain(EntityType<?> type,ServerLevel level,ItemStack stack,LivingEntity owner,BlockPos pos,EntitySpawnReason reason,boolean align,boolean invert,Operation<Entity> original) {
        Entity entity=original.call(type,level,stack,owner,pos,reason,align,invert);
        if(entity!=null && SkyLink.active() && level.getBlockState(pos).isAir()) {
            // Vanilla rounds a clicked surface to a block cell. The native floor
            // can pass through that cell, leaving a spawned body below its plane.
            var from=new Vec3(entity.getX(),pos.getY()+1.0,entity.getZ());
            var floor=SkyClip.cast(from,from.add(0,-2,0));
            if(floor!=null && floor.ny()>0.5 && entity.getY()<floor.y())
                entity.setPos(entity.getX(),floor.y()+0.001,entity.getZ());
        }
        return entity;
    }
}
