package dev.sohcraft.client.mixin;

import dev.sohcraft.client.item.ItemViewState;
import dev.sohcraft.client.item.ItemViewPose;
import dev.sohcraft.item.ZeldaItem;
import net.minecraft.client.renderer.item.*;
import net.minecraft.world.item.*;
import net.minecraft.world.level.Level;
import net.minecraft.world.entity.ItemOwner;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ItemModelResolver.class)
public abstract class ItemViewResolverMixin {
    @Inject(method = "updateForTopItem", at = @At("TAIL"))
    private void sohcraft$itemView(ItemStackRenderState state, ItemStack stack, ItemDisplayContext context, Level level, ItemOwner owner, int seed, CallbackInfo ci) {
        ((ItemViewState)state).sohcraft$setItemView(!stack.isEmpty() && stack.getItem() instanceof ZeldaItem item ? item.definition.key() : null,
            ItemViewPose.blocking(context, stack, owner));
    }
}
