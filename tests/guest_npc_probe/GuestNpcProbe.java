package dev.sohcraft.tests;

import dev.sohcraft.client.*;
import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import com.google.gson.*;
import java.nio.file.*;
import java.lang.foreign.ValueLayout;
import java.nio.charset.StandardCharsets;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;

/** Disposable local LAN checks; both native processes use the original engine handlers. */
public final class GuestNpcProbe implements ClientModInitializer {
    private int advanceTick;
    private boolean hosted,ready;private long next;private String last="";
    private static void log(String line){try{Files.writeString(Path.of("coop-modes.log"),line+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player!=null&&Files.exists(Path.of("walk-steve.txt"))&&!SkyClient.sky().nativePlayer()&&!SkyClient.sky().loading())
                mc.player.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(0.08,0,0));
        });
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(mc.player==null||!SkyLink.active())return;
        if(Files.exists(Path.of("advance.txt"))&&++advanceTick%5==0)SkyLink.pushEvent(Proto.EV_NATIVE_INTERACT,0,0,0,0,0,0);
        boolean host=System.getProperty("sohcraft.mpRole","").equals("host");
        if(host&&!hosted&&mc.getSingleplayerServer()!=null&&mc.getSingleplayerServer().isPublished()){
            hosted=true;AnchorClient.host();log("PASS host starts production Anchor transport");
        }
        var memory=SkyLink.anchorMemory();int role=memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+4);
        int epoch=memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+12);
        if(role>0&&AnchorMemory.status(memory,epoch)==2&&!ready){ready=true;log("PASS native co-op ready role="+role);}
        long now=System.currentTimeMillis();if(now<next)return;next=now+500;
        try{
            var report=new JsonObject();report.addProperty("ready",ready);report.addProperty("world",SkyClient.sky().worldId);
            report.addProperty("loading",SkyClient.sky().loading());report.addProperty("linkControl",SkyClient.sky().linkControl());
            report.addProperty("nativePlayer",SkyClient.sky().nativePlayer());
            var inv=InventorySnapshot.read();if(inv!=null){report.addProperty("quest",Integer.toUnsignedLong(inv.quest()));report.addProperty("equipment",inv.equipment());}
            var others=new JsonArray();for(var player:mc.level.players())if(player!=mc.player){
                var view=new JsonObject();view.addProperty("uuid",player.getUUID().toString());view.addProperty("nativeLink",AnchorClient.rendersNativeLink(player.getUUID(),SkyClient.sky().worldId));
                view.addProperty("x",player.getX());view.addProperty("y",player.getY());view.addProperty("z",player.getZ());others.add(view);
                view.addProperty("walk",player.walkAnimation.position());view.addProperty("walkSpeed",player.walkAnimation.speed());
            }report.add("others",others);Files.writeString(Path.of("state.json"),report.toString());
            if(!ready||!Files.exists(Path.of("command.json")))return;
            String command=Files.readString(Path.of("command.json"));if(command.equals(last))return;
            var p=JsonParser.parseString(command).getAsJsonObject();String id=p.remove("probeId").getAsString();
            p.addProperty("sohcraftSession",new String(memory.asSlice(Proto.OFF_COOP_CONTROL+16,40).toArray(ValueLayout.JAVA_BYTE),StandardCharsets.UTF_8).split("\u0000",2)[0]);
            p.addProperty("sohcraftNonce",memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+56));
            p.addProperty("clientId",memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+8));
            if(!AnchorMemory.write(memory,Proto.OFF_ANCHOR_TO_SOH,Proto.ANCHOR_RING_BYTES,p.toString()))return;
            ClientPlayNetworking.send(new AnchorRelay.Packet(p.get("sohcraftSession").getAsString(),p.toString()));
            last=command;log("SENT "+id+" "+p.get("type").getAsString());
        }catch(Exception e){log("FAIL "+e);}
    });}
}
