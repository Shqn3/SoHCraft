package dev.sohcraft.tests;

import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.ZeldaItems;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.CameraType;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.item.ItemStack;

/** Actual camera transitions in an isolated development world; no simulated renderer calls. */
public final class CameraPerfProbe implements ClientModInitializer {
    private int stage=-1;
    private long start,report;
    private static final String[] NAMES={"first","back-empty","back-shield","front-shield","back-reflection","front-mirror-lens","still-mirror-lens","first-return"};
    private void log(String line) {try {Files.writeString(Path.of("camera-perf.log"),line+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player==null||mc.level==null||!SkyClient.linked()||SkyClient.sky().loading())return;
            // Measurement starts after the controller activates the native test window.
            if(!Files.exists(Path.of("start")))return;
            long now=System.nanoTime();if(start==0)start=now;
            int next=(int)((now-start)/25_000_000_000L);
            if(next>=NAMES.length){if(stage!=next){stage=next;log("DONE actual camera performance sequence");}return;}
            if(next!=stage){stage=next;log("STAGE "+NAMES[stage]);}
            mc.gui.setScreen(null);
            mc.options.setCameraType(stage==0||stage==7?CameraType.FIRST_PERSON:stage==3||stage==5?CameraType.THIRD_PERSON_FRONT:CameraType.THIRD_PERSON_BACK);
            boolean mirror=stage==5||stage==6;
            mc.player.setItemInHand(InteractionHand.MAIN_HAND,stage==1?ItemStack.EMPTY:new ItemStack(ZeldaItems.ITEMS.get(mirror?15:stage==4?6:59)));
            mc.player.setItemInHand(InteractionHand.OFF_HAND,stage==1?ItemStack.EMPTY:new ItemStack(ZeldaItems.ITEMS.get(mirror?64:stage==4?62:63)));
            if(stage!=6)mc.player.setYRot(mc.player.getYRot()+1.5f);
            if(now-report>=1_000_000_000L){report=now;log("SAMPLE "+NAMES[stage]+" minecraft_fps="+mc.getFps()+" detached="+mc.gameRenderer.mainCamera().isDetached());}
        });
    }
}
