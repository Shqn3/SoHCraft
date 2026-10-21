package dev.sohcraft.player;

import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import net.minecraft.resources.Identifier;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.ai.attributes.AttributeModifier;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.entity.player.Player;

/** Scale the actual player, so rendering, pose dimensions and camera agree on both sides. */
public final class LinkPlayerScale {
    public static final Identifier MODIFIER = Identifier.fromNamespaceAndPath("sohcraft", "link_age_scale");
    private LinkPlayerScale() {}

    // Player_GetHeight in SoH: LINK_AGE_ADULT=0 (68 units), LINK_AGE_CHILD=1 (44 units).
    // World coordinates and block size retain the existing 40 native units per block.
    public static double forAge(int age) {
        return (age == 1 ? 44.0 : 68.0) / (1.8 * Proto.UNITS_PER_BLOCK);
    }

    public static void sync(Player player) {
        if (!(player instanceof ServerPlayer) && !player.isLocalPlayer()) return;
        var scale = player.getAttribute(Attributes.SCALE);
        if (scale == null) return;
        if (dev.sohcraft.net.PlayerBridge.sky(player)==null) {
            if (scale.removeModifier(MODIFIER)) player.refreshDimensions();
            return;
        }
        InventorySnapshot inventory = dev.sohcraft.net.PlayerBridge.inventory(player);
        var sky = dev.sohcraft.net.PlayerBridge.sky(player);
        // Keep the previous body through a loading screen or torn snapshot; the next
        // coherent age snapshot replaces it before movement resumes.
        if (inventory == null || sky == null || !sky.inGame() || sky.loading()) return;
        double amount = forAge(inventory.age()) - 1;
        var previous = scale.getModifier(MODIFIER);
        if (previous != null && previous.amount() == amount
                && previous.operation() == AttributeModifier.Operation.ADD_MULTIPLIED_TOTAL) return;
        scale.addOrUpdateTransientModifier(new AttributeModifier(MODIFIER, amount,
                AttributeModifier.Operation.ADD_MULTIPLIED_TOTAL));
        // Refresh now, before collision/pose selection, rather than waiting for the
        // ordinary dirty-attribute pass. No base values or other mods are overwritten.
        player.refreshDimensions();
    }
}
