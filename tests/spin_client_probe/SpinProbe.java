package dev.sohcraft.tests;
import dev.sohcraft.item.*;
import dev.sohcraft.client.SpinInput;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import java.nio.file.*;
import net.minecraft.world.entity.monster.zombie.Zombie;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.InteractionHand;
public class SpinProbe implements ClientModInitializer {
    private int phase,ticks;private volatile Zombie front,back,outside;private volatile float expected;
    private static void report(boolean ok,String message) {
        try{Files.writeString(Path.of("sohcraft-spin-probe.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        var inv=InventorySnapshot.read();if(inv==null||mc.player==null||mc.getSingleplayerServer()==null)return;
        int next=inv.dungeon();if(next<1||next>6)return;
        var server=mc.getSingleplayerServer();var uuid=mc.player.getUUID();
        if(next!=phase){phase=next;ticks=0;SpinInput.key.setDown(false);mc.options.keyUse.setDown(false);
            int testPhase=phase;
            server.execute(()->{var player=server.getPlayerList().getPlayer(uuid);if(player==null)return;
                ZeldaItems.equip(player,ItemIds.SWORD_MASTER);
                if(front!=null){front.discard();back.discard();outside.discard();}
                front=new Zombie(net.minecraft.world.entity.EntityTypes.ZOMBIE,player.level());back=new Zombie(net.minecraft.world.entity.EntityTypes.ZOMBIE,player.level());outside=new Zombie(net.minecraft.world.entity.EntityTypes.ZOMBIE,player.level());
                Zombie[] mobs={front,back,outside};double[] offsets={1.5,-1.5,6.0};
                for(int i=0;i<3;i++){var z=mobs[i];z.setNoAi(true);z.setNoGravity(true);z.getAttribute(Attributes.MAX_HEALTH).setBaseValue(1000);
                    z.getAttribute(Attributes.ARMOR).setBaseValue(0);z.setHealth(1000);
                    z.addEffect(new net.minecraft.world.effect.MobEffectInstance(net.minecraft.world.effect.MobEffects.FIRE_RESISTANCE,1200,0,false,false));
                    z.setPos(player.getX(),player.getY()+1.01,player.getZ()+offsets[i]);player.level().addFreshEntity(z);}
                expected=(float)player.getAttributeValue(Attributes.ATTACK_DAMAGE)*(testPhase==3?4:2);
            });
        }
        int tick=++ticks;int currentPhase=phase;
        if(tick==20){report(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(ItemIds.SWORD_MASTER)),"equipped sword phase "+phase);
            server.execute(()->{var player=server.getPlayerList().getPlayer(uuid);if(player!=null)expected=(float)player.getAttributeValue(Attributes.ATTACK_DAMAGE)*(currentPhase==3?4:2);});SpinInput.key.setDown(true);}
        int release=phase==1?25:phase==2?45:65;
        if(phase==5&&tick==38){server.execute(()->{var player=server.getPlayerList().getPlayer(uuid);if(player!=null)ZeldaItems.equip(player,ItemIds.BOMB);});}
        if(phase==6&&tick==38)mc.options.keyUse.setDown(true);
        if(tick==release)SpinInput.key.setDown(false);
        if(tick==100){mc.options.keyUse.setDown(false);
            server.execute(()->{var player=server.getPlayerList().getPlayer(uuid);if(player==null)return;
                boolean attacked=currentPhase>=2&&currentPhase<=4;
                report(front!=null&&Math.abs(front.getHealth()-(attacked?1000-expected:1000))<0.01,"actual server front mob "+(attacked?"takes charged damage":"takes no cancelled/tap damage")+" phase "+currentPhase+" health="+(front==null?0:front.getHealth()));
                report(back!=null&&Math.abs(back.getHealth()-(attacked?1000-expected:1000))<0.01,"actual server rear mob follows radial attack phase "+currentPhase);
                report(outside!=null&&outside.getHealth()==1000,"outside mob stays unharmed phase "+currentPhase);
                if(currentPhase==6)report(player.getOffhandItem().getItem() instanceof ZeldaItem item&&item.definition.shield(),"right click keeps shield available and cancels charge");
            });
            report(true,"DONE phase "+phase);
        }
    });}
}
