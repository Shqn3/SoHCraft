package dev.sohcraft.client.mixin;

import com.llamalad7.mixinextras.injector.wrapmethod.WrapMethod;
import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.mojang.blaze3d.vertex.PoseStack;
import dev.sohcraft.client.item.*;
import dev.sohcraft.item.ItemViewSettings;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.world.item.ItemDisplayContext;
import org.spongepowered.asm.mixin.*;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ItemStackRenderState.class)
public abstract class ItemViewRenderMixin implements ItemViewState {
    @Shadow ItemDisplayContext displayContext;
    @Unique private String sohcraft$itemKey;
    @Unique private boolean sohcraft$blocking;
    @Override public void sohcraft$setItemView(String key, boolean blocking) { sohcraft$itemKey = key; sohcraft$blocking = blocking; }
    @Inject(method = "clear", at = @At("HEAD"))
    private void sohcraft$clearItemView(CallbackInfo ci) { sohcraft$itemKey = null; sohcraft$blocking = false; }
    @WrapMethod(method = "submit")
    private void sohcraft$adjustItemView(PoseStack pose, SubmitNodeCollector collector, int light, int overlay, int outline, Operation<Void> original) {
        var view = ItemViewPose.view(displayContext);
        if (view != null) view = view.withBlocking(sohcraft$blocking);
        var value = sohcraft$itemKey == null || view == null ? ItemViewSettings.Transform.DEFAULT : ItemViewConfig.get(sohcraft$itemKey, view);
        if (value.equals(ItemViewSettings.Transform.DEFAULT)) { original.call(pose, collector, light, overlay, outline); return; }
        pose.pushPose();
        try { ItemViewPose.apply(pose, value, displayContext.leftHand()); original.call(pose, collector, light, overlay, outline); }
        finally { pose.popPose(); }
    }
}
