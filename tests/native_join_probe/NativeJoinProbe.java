package dev.sohcraft.tests;
import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import dev.sohcraft.world.SkyCollision;
import java.nio.file.*;
import java.lang.foreign.ValueLayout;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
public final class NativeJoinProbe implements ClientModInitializer {
 private int ticks,localTicks; private boolean hosted,joined;
 private void log(String s){try{Files.writeString(Path.of("native-join-probe.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  boolean host=System.getProperty("sohcraft.mpRole","").equals("host");
  if(mc.player!=null&&SkyLink.active()){
   if(host&&!hosted&&mc.getSingleplayerServer()!=null&&mc.getSingleplayerServer().isPublished()&&SkyClient.sky().inGame()){
    hosted=true;AnchorClient.host();log("START production Anchor hosting");
   }
   if(!host&&!joined&&mc.isLocalServer()&&++localTicks>=100){joined=true;log("JOIN production friend flow");MirrorWorld.joinFriend(mc,"127.0.0.1:25603");return;}
  }
  if(++ticks%20!=0)return;
  if(mc.player==null){log("WAIT player screen="+(mc.gui.screen()==null?"null":mc.gui.screen().getClass().getSimpleName()));return;}
  var sky=SkyClient.sky();var map=SkyLink.segment();
  int ack=map==null?0:map.get(ValueLayout.JAVA_INT,Proto.OFF_MC_STATE+Proto.MS_TELEPORT_ACK);
  int x=(int)Math.floor(mc.player.getX()),y=(int)Math.floor(mc.player.getY()),z=(int)Math.floor(mc.player.getZ());
  log("STATE flags="+sky.flags+" world="+sky.worldId+" epoch="+sky.collisionEpoch+" tp="+sky.teleportSeq+" ack="+ack
   +" loaded="+mc.player.connection.hasClientLoaded()+" screen="+(mc.gui.screen()==null?"null":mc.gui.screen().getClass().getSimpleName())
   +" chunk="+mc.level.getChunkSource().hasChunk(x>>4,z>>4)+" regions="+SkyCollision.regionCount()+" known="+SkyCollision.isKnown(x,y,z)+","+SkyCollision.isKnown(x,y-1,z)+","+SkyCollision.isKnown(x,y-8,z)
   +" matching="+SkyCollision.itemTerrainReady(sky.collisionEpoch,x,y,z)+" players="+mc.level.players().size()+" position="+mc.player.position());
 });}
}
