package dev.sohcraft.item;

import net.minecraft.server.level.ServerLevel;
import net.minecraft.sounds.SoundEvents;
import net.minecraft.sounds.SoundSource;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.BowItem;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.ItemUseAnimation;
import net.minecraft.world.level.Level;

/** Vanilla bow timing, velocity, gravity, critical shots and enchantments; native ammo and projectile artwork. */
public final class ZeldaBowItem extends ZeldaItem {
    public ZeldaBowItem(ItemDefinition definition,Properties properties){super(definition,properties);}
    @Override public InteractionResult use(Level level,Player player,InteractionHand hand) {
        var state=dev.sohcraft.net.PlayerBridge.inventory(player);if(state==null||!state.loadout().contains(definition.id())||state.ammo(ZeldaAmmo.slot(definition.id()))<=0||state.magic()<ZeldaAmmo.magic(definition.id()))return InteractionResult.FAIL;
        player.startUsingItem(hand);return InteractionResult.CONSUME;
    }
    @Override public ItemUseAnimation getUseAnimation(ItemStack stack){return ItemUseAnimation.BOW;}
    @Override public boolean releaseUsing(ItemStack stack,Level level,LivingEntity user,int remaining) {
        if(!(user instanceof Player player))return false;
        float power=BowItem.getPowerForTime(getUseDuration(stack,user)-remaining);if(power<0.1f)return false;
        if(level instanceof ServerLevel server) {
            var state=dev.sohcraft.net.PlayerBridge.inventory(player);if(state==null||!state.loadout().contains(definition.id()))return false;
            if(!ZeldaAmmo.consume(player,definition.id()))return false;
            ZeldaArrow arrow=new ZeldaArrow(server,player,stack,definition.id());
            arrow.setCritArrow(power==1);arrow.shootFromRotation(player,player.getXRot(),player.getYRot(),0,power*3,1);
            net.minecraft.world.entity.projectile.Projectile.spawnProjectile(arrow,server,stack);
        }
        level.playSound(null,player.getX(),player.getY(),player.getZ(),SoundEvents.ARROW_SHOOT,SoundSource.PLAYERS,1,
            1/(level.getRandom().nextFloat()*0.4f+1.2f)+power*0.5f);
        player.awardStat(net.minecraft.stats.Stats.ITEM_USED.get(this));return true;
    }
}
