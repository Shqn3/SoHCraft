package dev.sohcraft.item;

import net.minecraft.world.InteractionHand;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.ItemUseAnimation;
import net.minecraft.world.level.Level;

public class ZeldaItem extends Item {
    public final ItemDefinition definition;
    public ZeldaItem(ItemDefinition definition,Properties properties){super(properties);this.definition=definition;}
    @Override public InteractionResult use(Level level,Player player,InteractionHand hand) {
        if(!definition.usable())return InteractionResult.PASS;
        if(definition.shield()){player.startUsingItem(hand);return InteractionResult.CONSUME;}
        // Hookshot/longshot/boomerang fire the native actor on this press. Keep the use
        // latch until release so holding the mouse never repeats the shot.
        if(definition.sword()||definition.id()==17||definition.id()==0)return InteractionResult.PASS;
        if(!level.isClientSide())ZeldaItems.request(player,definition.id(),2);
        player.startUsingItem(hand); // One use event per right-button press, including toggled items and consumables.
        return InteractionResult.SUCCESS;
    }
    @Override public int getUseDuration(ItemStack stack,LivingEntity entity){return 72000;}
    @Override public ItemUseAnimation getUseAnimation(ItemStack stack) {
        return definition.shield()?ItemUseAnimation.BLOCK:definition.heldUse()?ItemUseAnimation.BOW:ItemUseAnimation.NONE;
    }
    @Override public boolean releaseUsing(ItemStack stack,Level level,LivingEntity entity,int remaining) {
        if(!level.isClientSide()&&!definition.minecraftWeapon()&&!definition.clickFiredTool()&&entity instanceof Player player)ZeldaItems.request(player,definition.id(),8);return true;
    }
    @Override public boolean canFitInsideContainerItems(){return false;}
    @Override public void inventoryTick(ItemStack stack,net.minecraft.server.level.ServerLevel level,net.minecraft.world.entity.Entity entity,net.minecraft.world.entity.EquipmentSlot slot) {
        // The original save owns stick/knife/shield breakage; Minecraft's tool durability is not a second counter.
        if(stack.isDamaged())stack.setDamageValue(0);
    }
}
