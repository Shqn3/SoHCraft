package dev.sohcraft.client.item;

import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.math.Axis;
import dev.sohcraft.item.ItemViewSettings;
import dev.sohcraft.item.ZeldaItem;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.*;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.ItemDisplayContext;

public final class ItemViewPose {
    public static boolean blocking(ItemDisplayContext context, ItemStack stack, ItemOwner owner) {
        if (view(context) == null || !(stack.getItem() instanceof ZeldaItem item) || !item.definition.shield()
            || !(owner instanceof LivingEntity living) || !living.isUsingItem()
            || !ItemStack.isSameItemSameComponents(stack, living.getUseItem())) return false;
        // Rendering raises the shield immediately; isBlocking() waits for the damage-block delay.
        // Physical left/right contexts must also match the active logical hand, even for left-handed players.
        HumanoidArm arm = living.getUsedItemHand() == InteractionHand.MAIN_HAND ? living.getMainArm() : living.getMainArm().getOpposite();
        return context.leftHand() == (arm == HumanoidArm.LEFT);
    }
    public static ItemViewSettings.View view(ItemDisplayContext context) {
        return switch (context) {
            case FIRST_PERSON_LEFT_HAND, FIRST_PERSON_RIGHT_HAND -> ItemViewSettings.View.FIRST_PERSON;
            case THIRD_PERSON_LEFT_HAND, THIRD_PERSON_RIGHT_HAND -> ItemViewSettings.View.THIRD_PERSON;
            default -> null;
        };
    }
    public static void apply(PoseStack pose, ItemViewSettings.Transform value, boolean leftHand) {
        // Offsets are model units (16 = one Minecraft block), along the hand's axes.
        // Scale around the hand anchor, before the item's original display transform.
        pose.translate((leftHand ? -value.x() : value.x()) / 16, value.y() / 16, value.z() / 16);
        // Rotations use the local grip axes, composed X then Y then Z. A reflection
        // across X preserves X rotation and reverses Y/Z rotation in the left hand.
        if (value.rotationX() != 0) pose.rotateDegrees(Axis.XP, value.rotationX());
        if (value.rotationY() != 0) pose.rotateDegrees(Axis.YP, leftHand ? -value.rotationY() : value.rotationY());
        if (value.rotationZ() != 0) pose.rotateDegrees(Axis.ZP, leftHand ? -value.rotationZ() : value.rotationZ());
        pose.scale(value.scale(), value.scale(), value.scale());
    }
}
