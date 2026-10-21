package dev.sohcraft.combat;

import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.item.ZeldaItem;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import java.util.HashMap;
import java.util.Map;
import java.util.UUID;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.InteractionHand;

/** The server measures the hold; SoH approves native ownership, state and magic. */
public final class SpinAttack {
    private record Charge(ItemStack sword,int session,int started) {}
    private record Pending(UUID player,ItemStack sword,int session,int started,int age,int level) {}
    private static final Map<UUID,Charge> charges=new HashMap<>();
    private static final Map<Integer,Pending> pending=new HashMap<>();
    private static final Map<UUID,Integer> cooldown=new HashMap<>();
    private static int nextToken;
    private SpinAttack() {}
    public static void reset(){charges.clear();pending.clear();cooldown.clear();}
    private static InventorySnapshot eligible(ServerPlayer player) {
        var state=dev.sohcraft.net.PlayerBridge.inventory(player);var sky=dev.sohcraft.net.PlayerBridge.sky(player);
        if(state==null||sky==null||!player.isAlive()||player.isSpectator()||player.isUsingItem()
            ||player.isSwimming()||player.getAbilities().flying||(sky.flags&(Proto.SKY_NATIVE_PLAYER|Proto.SKY_MENU_OPEN|Proto.SKY_LOADING))!=0
            ||!(player.getMainHandItem().getItem() instanceof ZeldaItem sword)||!sword.definition.sword()
            ||!state.loadout().contains(sword.definition.id()))return null;
        return state;
    }
    public static void input(ServerPlayer player,int action) {
        if(action < -1 || action > 1)return;
        var id=player.getUUID();var server=player.level().getServer();int now=server.getTickCount();
        if(action<0){cancel(player);return;}
        var state=eligible(player);
        if(action==1) {
            if(state!=null&&now>=cooldown.getOrDefault(id,0)&&pending.values().stream().noneMatch(p->p.player().equals(id)))
                {charges.putIfAbsent(id,new Charge(player.getMainHandItem().copy(),state.session(),now));chargeEvent(player,0);}
            return;
        }
        var charge=charges.remove(id);
        if(charge==null||state==null||state.session()!=charge.session()||!ItemStack.isSameItemSameComponents(charge.sword(),player.getMainHandItem())){cancel(player);return;}
        int level=SpinCharge.level(now-charge.started());if(level==0){cancel(player);return;}
        nextToken=nextToken%65535+1;int token=nextToken;
        var sword=(ZeldaItem)charge.sword().getItem();
        pending.put(token,new Pending(id,charge.sword(),state.session(),now,state.age(),level));
        cooldown.put(id,now+20);
        dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_ZELDA_SPIN,token,0,0,0,0,level,sword.definition.id());
    }
    public static void tick(MinecraftServer server) {
        int now=server.getTickCount();
        charges.entrySet().removeIf(e->{var p=server.getPlayerList().getPlayer(e.getKey());var inv=p==null?null:eligible(p);
            boolean remove=inv==null||inv.session()!=e.getValue().session()||!ItemStack.isSameItemSameComponents(e.getValue().sword(),p.getMainHandItem())||now-e.getValue().started()>1200;
            if(p!=null){if(remove)dev.sohcraft.net.PlayerBridge.event(p,Proto.EV_SPIN_CHARGE,0,0,0,0,0,0,0);else if(now%4==0)chargeEvent(p,now-e.getValue().started());}return remove;});
        pending.entrySet().removeIf(e->now-e.getValue().started()>40);
        cooldown.entrySet().removeIf(e->e.getValue()<now);
    }
    public static void complete(ServerPlayer player,int token,int level) {
        var request=pending.get(token);if(request==null||!request.player().equals(player.getUUID()))return;
        pending.remove(token);var inv=eligible(player);
        if(level<1||level>request.level()||inv==null||inv.session()!=request.session()||!ItemStack.isSameItemSameComponents(request.sword(),player.getMainHandItem()))return;
        var world=player.level();double radius=SpinCharge.radius(level,request.age(),((ZeldaItem)request.sword().getItem()).definition.id());
        float damage=(float)player.getAttributeValue(Attributes.ATTACK_DAMAGE)*SpinCharge.multiplier(level);
        var source=world.damageSources().playerAttack(player);
        for(var mob:world.getEntitiesOfClass(LivingEntity.class,player.getBoundingBox().inflate(radius,0.25,radius))) {
            // Native targets were hit by SoH's accepted radial collider; never send them twice.
            if(mob==player||mob instanceof SoHActorEntity||!mob.isAlive()||mob.isAlliedTo(player)||!player.hasLineOfSight(mob))continue;
            var box=mob.getBoundingBox();double x=Math.max(box.minX,Math.min(player.getX(),box.maxX));double z=Math.max(box.minZ,Math.min(player.getZ(),box.maxZ));
            if(Math.hypot(x-player.getX(),z-player.getZ())>radius)continue;
            if(mob.hurtServer(world,source,damage))mob.knockback(0.5,mob.getX()-player.getX()==0?0.01:player.getX()-mob.getX(),player.getZ()-mob.getZ(),source,damage);
        }
        player.swing(InteractionHand.MAIN_HAND,net.minecraft.world.item.component.SwingAnimation.DEFAULT,true);player.resetAttackStrengthTicker();
        // SoH renders and sounds the original charge/spin actor; no duplicate Minecraft particle ring.
    }
    private static void chargeEvent(ServerPlayer player,int ticks) {
        if(player.getMainHandItem().getItem() instanceof ZeldaItem item)
            dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_SPIN_CHARGE,0,ticks,0,0,0,1,item.definition.id());
    }
    private static void cancel(ServerPlayer player) {
        charges.remove(player.getUUID());dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_SPIN_CHARGE,0,0,0,0,0,0,0);
    }
}
