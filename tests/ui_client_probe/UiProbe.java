package dev.sohcraft.tests;
import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.*;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.gui.screens.inventory.InventoryScreen;
public class UiProbe implements ClientModInitializer {
    private int ticks,phase,phaseTicks;private boolean checked;
    private static void check(boolean ok,String label) {
        try {Files.writeString(Path.of("sohcraft-ui-probe.log"),(ok?"PASS ":"FAIL ")+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            var inv=InventorySnapshot.read();if(mc.player==null||inv==null||++ticks<70)return;
            int next=inv.revision();if(next<1||next>5)return;
            if(next!=phase) {
                phase=next;phaseTicks=0;checked=false;
                if(phase==1||phase==3) {mc.gui.setScreen(new InventoryScreen(mc.player));mc.options.keyUp.setDown(true);}
            }
            if(++phaseTicks<8||checked)return;checked=true;
            if(phase==1)check(mc.gui.screen() instanceof InventoryScreen,"actual Minecraft inventory opens before native popup");
            if(phase==2) {
                check(mc.gui.screen()==null,"native dialogue handoff closes actual Minecraft inventory");
                check(!mc.options.keyUp.isDown(),"native dialogue handoff releases held Minecraft movement");
            }
            if(phase==3)check(mc.gui.screen() instanceof InventoryScreen,"native enemy movement preserves Minecraft inventory");
            if(phase==4)check(mc.gui.screen() instanceof InventoryScreen,"native vault preserves Minecraft inventory");
            if(phase==5){check(mc.gui.screen() instanceof InventoryScreen,"ordinary Minecraft control preserves inventory");mc.gui.screen().onClose();check(true,"DONE UI handoff");}
        });
    }
}
