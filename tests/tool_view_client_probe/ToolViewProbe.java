package dev.sohcraft.tests;
import dev.sohcraft.item.*;
import dev.sohcraft.client.SkyClient;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import java.nio.file.*;
public final class ToolViewProbe implements ClientModInitializer {
    private int tick;private boolean started;
    private static void check(boolean ok,String message){try{Files.writeString(Path.of("tool-view-client.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        var inv=InventorySnapshot.read();if(inv==null||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked()||SkyClient.sky().loading())return;
        int id=Integer.getInteger("sohcraft.testTool",14);
        if(!started){started=true;mc.getSingleplayerServer().execute(()->{var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());if(player!=null)ZeldaItems.equip(player,id);});}
        if(++tick==100){check(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(id)),"real Minecraft equips native click tool "+id);mc.options.keyUse.setDown(true);}
        if(tick==170){check(mc.player.isUsingItem(),"holding right-click keeps debounce latch");check(!SkyClient.sky().nativePlayer()&&!SkyClient.sky().nativeCamera(),"Steve keeps movement and camera after firing and catch while still held");check(mc.level.getEntitiesOfClass(ZeldaArrow.class,mc.player.getBoundingBox().inflate(30),a->a.tool()).isEmpty(),"no duplicate Minecraft tool arrow");}
        if(tick==180)mc.options.keyUse.setDown(false);
        if(tick==195)check(!mc.player.isUsingItem(),"release clears actual Minecraft use latch");
        if(tick==200)mc.options.keyUse.setDown(true);
        if(tick==201)mc.options.keyUse.setDown(false);
        if(tick==285){check(!SkyClient.sky().nativeCamera()&&!SkyClient.sky().nativePlayer(),"quick tap returns Steve control after native return");check(!mc.player.isUsingItem(),"quick tap leaves no stuck Minecraft use");check(true,"DONE actual linked click tool "+id);}
        // Optional rendering observation after the formal two-shot check.
        // This private marker cannot be enabled in the shipped mod.
        if(tick>300&&id==10&&Files.exists(Path.of("tool-view-visual-repeat"))) {
            if(tick%30==0)mc.options.keyUse.setDown(true);
            if(tick%30==1)mc.options.keyUse.setDown(false);
        }
    });}
}
