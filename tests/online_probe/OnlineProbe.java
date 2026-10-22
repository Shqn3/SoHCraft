package dev.sohcraft.tests;

import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import com.google.gson.*;
import java.lang.foreign.ValueLayout;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;

/**
 * Disposable live check of ShipwrightOnline co-op over the Minecraft relay. The host starts the session as
 * /sohcraft host would (mode.txt: story or mmo, re-read to test switching); both sides report the native state.
 */
public final class OnlineProbe implements ClientModInitializer {
    private int hostedMode,lastState=-1,lastRole=-1;private long next;
    private static void log(String line){
        try{Files.writeString(Path.of("online.log"),System.currentTimeMillis()+" "+line+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    public void onInitializeClient(){
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player==null||!SkyLink.active())return;
            var memory=SkyLink.coopMemory();if(memory==null)return;
            boolean host=System.getProperty("sohcraft.mpRole","").equals("host");
            var server=mc.getSingleplayerServer();
            if(host&&server!=null&&server.isPublished()){
                int mode=Proto.COOP_STORY;
                try{if(Files.exists(Path.of("mode.txt")))mode=OnlineProtocol.parseMode(Files.readString(Path.of("mode.txt")).trim());}catch(Exception ignored){}
                if(mode!=0&&mode!=hostedMode){hostedMode=mode;OnlineClient.host(mode);log("HOST requested "+OnlineProtocol.describe(mode));}
            }
            int epoch=memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+12);
            var status=CoopMemory.status(memory,epoch);
            if(status.state()!=lastState||OnlineClient.role()!=lastRole){
                lastState=status.state();lastRole=OnlineClient.role();
                log("STATE role="+lastRole+" mode="+OnlineClient.mode()+" state="+lastState+" serverPort="+status.serverPort());
            }
            long now=System.currentTimeMillis();if(now<next)return;next=now+500;
            try{
                var report=new JsonObject();
                report.addProperty("role",OnlineClient.role());report.addProperty("mode",OnlineClient.mode());
                report.addProperty("state",status.state());report.addProperty("serverPort",status.serverPort());
                report.addProperty("world",SkyClient.sky().worldId);report.addProperty("nativePlayer",SkyClient.sky().nativePlayer());
                report.addProperty("loading",SkyClient.sky().loading());report.addProperty("name",mc.getUser().getName());
                var others=new JsonArray();
                for(var player:mc.level.players())if(player!=mc.player){
                    var view=new JsonObject();view.addProperty("name",player.getName().getString());
                    view.addProperty("nativeLink",OnlineClient.rendersNativeLink(player.getUUID(),SkyClient.sky().worldId));
                    view.addProperty("x",player.getX());view.addProperty("y",player.getY());view.addProperty("z",player.getZ());
                    others.add(view);
                }
                report.add("others",others);
                // The names SoH receives for hiding native puppets of Steve players.
                var steve=new JsonArray();long p=Proto.OFF_COOP_PLAYERS;int count=memory.get(ValueLayout.JAVA_INT,p+4);
                for(int i=0;i<count&&i<Proto.MAX_COOP_NAMES;i++)
                    steve.add(memory.getString(p+40+(long)i*Proto.COOP_NAME_BYTES));
                report.add("steveNames",steve);report.addProperty("self",memory.getString(p+8));
                Files.writeString(Path.of("state.json"),report.toString());
            }catch(Exception e){log("FAIL "+e);}
        });
    }
}
