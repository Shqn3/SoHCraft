package dev.sohcraft.tests;
import dev.sohcraft.client.*;import dev.sohcraft.link.*;import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
public final class AnchorProbe implements ClientModInitializer{
 private boolean hosted,connected,players;
 private static void report(String s){try{Files.writeString(Path.of("anchor-probe.log"),"PASS "+s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(mc.player==null||!SkyLink.active())return;
  boolean host=System.getProperty("sohcraft.mpRole","").equals("host");
  if(host&&!hosted&&mc.getSingleplayerServer()!=null&&mc.getSingleplayerServer().isPublished()){hosted=true;AnchorClient.host();report("host starts Anchor through production client entry point");}
  var s=SkyLink.anchorMemory();int role=s.get(java.lang.foreign.ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+4);
  int epoch=s.get(java.lang.foreign.ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+12);
  if(role>0&&!connected&&AnchorMemory.status(s,epoch)==2){connected=true;report((host?"host":"guest")+" native mapping reports co-op ready");}
  if(!players&&mc.level.players().size()>=2){players=true;report("two actual Minecraft clients see each other");}
 });}
}

