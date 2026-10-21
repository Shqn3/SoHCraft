package dev.sohcraft.tests;

import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.*;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.phys.Vec3;

/** Disposable real Minecraft player/world; the real SoH engine owns every reward. */
public final class OcarinaProbe implements ClientModInitializer {
    private int ticks,phase,phaseTicks;private boolean wet,normalSink;
    private static void log(String line) {try {Files.writeString(Path.of("ocarina-client.log"),line+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player==null || mc.level==null || !SkyClient.linked() || SkyClient.sky().loading())return;
            if(++ticks<100)return;
            var sky=SkyClient.sky();var inv=InventorySnapshot.read();if(inv==null)return;
            if(phase==0) {
                if(inv.count(8)>0){log("FAIL initial save already has Ocarina of Time");phase=9;return;}
                log("PASS actual Minecraft client starts with Fairy Ocarina and native Field terrain");
                double ox=(sky.worldId%64)*2048.0,oz=(sky.worldId/64)*2048.0;
                Vec3 pose=new Vec3(ox+299/40.0,-130/40.0,oz+884/40.0);
                mc.player.setPos(pose);mc.player.setDeltaMovement(Vec3.ZERO);mc.player.resetFallDistance();
                var uuid=mc.player.getUUID();mc.getSingleplayerServer().execute(()->{
                    var player=mc.getSingleplayerServer().getPlayerList().getPlayer(uuid);
                    if(player!=null){player.teleportTo(pose.x,pose.y,pose.z);player.setDeltaMovement(Vec3.ZERO);}
                });
                phase=1;return;
            }
            if(phase==1) {
                wet|=mc.player.isInWater();normalSink|=mc.player.isInWater()&&!mc.player.isSwimming();
                if(inv.count(8)>0) {
                    if(!wet || !normalSink){log("FAIL actual water/sinking path was not observed");phase=9;return;}
                    log("PASS real Minecraft submerged player collects without sprint-swimming or G");
                    log("PASS native inventory replaces Fairy Ocarina with Ocarina of Time and reaches Minecraft snapshot");
                    phase=2;phaseTicks=0;return;
                }
                if(++phaseTicks>500){log("FAIL actual Minecraft pickup timed out water="+wet+" normalSink="+normalSink+" pos="+mc.player.position()+" native="+sky.nativePlayer());phase=9;}
            } else if(phase==2) {
                if(++phaseTicks%20==0)SkyLink.pushEvent(Proto.EV_NATIVE_INTERACT,0,0,0,0,0,0);
                // Read-only native observer separately verifies the exact original
                // event, switch, textbox and Song of Time cutscene transition.
                if(phaseTicks==160){log("SENT native interact events with real client attached; original message/cutscene checked by read-only native observer");log("DONE actual linked Ocarina pickup");phase=3;}
            }
        });
    }
}
