package dev.sohcraft.tests;
import dev.sohcraft.item.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import java.nio.file.*;
public class ExplosiveProbe implements ClientModInitializer {
    private int phase,ticks;private boolean finished;
    private static void report(boolean ok,String message) {
        try {Files.writeString(Path.of("sohcraft-explosive-probe.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            var inv=InventorySnapshot.read();if(inv==null||mc.player==null||mc.getSingleplayerServer()==null)return;
            int next=inv.dungeon();if(next!=1&&next!=2)return;
            int id=next==1?ItemIds.BOMB:ItemIds.BOMBCHU;
            if(next!=phase) {phase=next;ticks=0;finished=false;
                mc.options.keyUse.setDown(false);
                mc.getSingleplayerServer().execute(()->{
                    var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());
                    if(player!=null)ZeldaItems.equip(player,id);
                });
            }
            if(finished)return;int tick=++ticks;
            String label=id==ItemIds.BOMB?"bomb":"Bombchu";
            if(tick==20) {report(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(id)),label+" mirror equips in actual Minecraft");mc.options.keyUse.setDown(true);}
            if(tick==60) {
                report(mc.player.isUsingItem(),label+" holds actual Minecraft use for two seconds");
                report(inv.count(id)==0&&mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(id)),label+" last-ammo mirror survives while carried");
                mc.getSingleplayerServer().execute(()->{
                    var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());
                    report(player!=null&&player.getMainHandItem().is(ZeldaItems.ITEMS.get(id)),label+" server retains last-ammo mirror");
                });
                mc.options.keyUse.setDown(false);
            }
            if(tick==70)report(!mc.player.isUsingItem(),label+" first use releases normally");
            if(tick==80)mc.options.keyUse.setDown(true);
            if(tick==100)mc.options.keyUse.setDown(false);
            if(tick==110){finished=true;report(true,"DONE actual Minecraft "+label+" use sequence");}
        });
    }
}
