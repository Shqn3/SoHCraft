package dev.sohcraft.tests;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.client.SkyCollider;
import dev.sohcraft.world.TriCollider;
import dev.sohcraft.link.SkyLink;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import java.nio.file.*;
public final class FloorHandoffProbe implements ClientModInitializer {
 private int ticks,seq=-1,epochs; private double startY; private boolean ready,failed;
 private static void log(String s){try{Files.writeString(Path.of("floor-handoff-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 private void check(boolean ok,String s){log((ok?"PASS ":"FAIL ")+s);failed|=!ok;}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(mc.player==null||!SkyClient.linked()||SkyClient.sky().loading()||!SkyClient.sky().inGame())return;
  var sky=SkyClient.sky();
  if(seq!=sky.teleportSeq){seq=sky.teleportSeq;ticks=0;ready=false;epochs++;log("handoff="+epochs+" native="+sky.nativePlayer()+" pos="+sky.x+","+sky.y+","+sky.z);}
  if(sky.nativePlayer())return;
  try{var hold=SkyClient.class.getDeclaredField("holdPos");hold.setAccessible(true);if(hold.get(null)!=null)return;}catch(Exception e){throw new RuntimeException(e);}
  if(!ready){ready=true;startY=sky.y;double old=SkyCollider.groundAt(sky.x,sky.y,sky.z,2.5),ground=SkyCollider.groundAt(sky.x,sky.y,sky.z,TriCollider.HANDOFF_FLOOR_TOLERANCE);
   log("floors old="+old+" new="+ground+" feet="+startY);check(Math.abs(mc.player.getY()-startY)<0.21,"handoff "+epochs+" preserves native entrance feet");
   if(epochs==1)check(old>startY+1&&ground<startY+0.21,"actual Impa cage roof reproduced as old upward snap target");}
  ticks++;
  if(mc.player.getY()>startY+0.35&&!failed)check(false,"upward floor teleport at tick "+ticks+" y="+mc.player.getY());
  if(ticks==100){check(Math.abs(mc.player.getY()-startY)<0.21,"handoff "+epochs+" stays inside cage for five seconds");var uuid=mc.player.getUUID();double expected=startY;
   mc.getSingleplayerServer().execute(()->{var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(uuid);check(sp!=null&&Math.abs(sp.getY()-expected)<0.21,"integrated server agrees with cage floor "+epochs);});log("READY toggle F8 twice for native handoff");}
 });}
}
