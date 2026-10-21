package dev.sohcraft.tests;

import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.ZeldaItems;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.CameraType;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.item.ItemStack;

/** Real GPU/bridge material dispatch plus camera-selected visual inspection. Test JAR only. */
public final class ReflectionProbe implements ClientModInitializer {
    private boolean checked;
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player==null||mc.level==null||!SkyClient.linked()||SkyClient.sky().loading())return;
            if(!checked){
                checked=true;
                try {var run=MaterialProbe.class.getDeclaredMethod("run",net.minecraft.client.Minecraft.class);run.setAccessible(true);run.invoke(null,mc);}
                catch(Exception e){throw new RuntimeException(e);}
            }
            mc.gui.setScreen(null);
            String view="first";
            try {if(Files.exists(Path.of("reflection-view")))view=Files.readString(Path.of("reflection-view")).trim();}catch(Exception e){throw new RuntimeException(e);}
            mc.options.setCameraType(view.equals("back")?CameraType.THIRD_PERSON_BACK:view.equals("front")?CameraType.THIRD_PERSON_FRONT:CameraType.FIRST_PERSON);
            mc.player.setItemInHand(InteractionHand.MAIN_HAND,new ItemStack(ZeldaItems.ITEMS.get(15)));
            mc.player.setItemInHand(InteractionHand.OFF_HAND,new ItemStack(ZeldaItems.ITEMS.get(64)));
            mc.player.setYRot(135);mc.player.setXRot(0);
        });
    }
}
