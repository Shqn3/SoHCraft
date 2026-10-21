package dev.sohcraft.tests;
import dev.sohcraft.item.*;
import dev.sohcraft.client.SkyClient;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import java.nio.file.*;
public final class NativeToolsProbe implements ClientModInitializer {
    private int tick;private boolean started;
    private static void check(boolean ok,String message){try{Files.writeString(Path.of("native-tools-client.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        var inv=InventorySnapshot.read();if(inv==null||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked()||SkyClient.sky().loading())return;
        int id=Integer.getInteger("sohcraft.testTool",10);
        if(!started){started=true;mc.getSingleplayerServer().execute(()->{var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());if(player!=null)ZeldaItems.equip(player,id);});}
        if(++tick==100){check(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(id)),"real Minecraft equips native tool "+id);mc.options.keyUse.setDown(true);}
        if(tick==150){check(mc.player.isUsingItem(),"real Minecraft keeps use held throughout native aim");check(SkyClient.sky().nativePlayer()&&!SkyClient.sky().nativeCamera(),"native aim keeps Steve camera and native position ownership");check(mc.level.getEntitiesOfClass(ZeldaArrow.class,mc.player.getBoundingBox().inflate(30),a->a.tool()).isEmpty(),"no duplicate Minecraft tool projectile");mc.options.keyUse.setDown(false);}
        if(tick==170)check(!mc.player.isUsingItem(),"actual Minecraft use releases normally");
        if(tick==250){check(!SkyClient.sky().nativeCamera(),"original tool flight/return keeps Steve view");check(true,"DONE actual linked native tool "+id);}
    });}
}
