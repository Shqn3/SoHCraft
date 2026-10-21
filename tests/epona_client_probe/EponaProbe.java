package dev.sohcraft.tests;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.link.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.CameraType;
import java.nio.file.*;
public final class EponaProbe implements ClientModInitializer {
 private int tick,wait;private boolean started,failed;private double x,z,yaw;
 private static synchronized void log(String s){try{Files.writeString(Path.of("epona-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 private void check(boolean ok,String s){log((ok?"PASS ":"FAIL ")+s);failed|=!ok;}
 private static void action(){SkyLink.pushEvent(Proto.EV_NATIVE_INTERACT,0,0,0,0,0,0);}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(mc.player==null||!SkyClient.linked()||SkyClient.sky().loading()||!SkyClient.sky().inGame())return;
  var s=SkyClient.sky();
  if(!started){if(!s.riding()||s.nativeCamera()||s.menuOpen()){if(++wait==400)check(false,"timed out waiting for native Epona riding view flags="+s.flags);return;}if(++wait<100)return;
   started=true;x=s.x;z=s.z;check(s.nativePlayer()&&!s.nativeCamera(),"Epona owns feet while Steve keeps first-person view");mc.options.keyUp.setDown(true);}
  tick++;
  if(s.riding()&&Math.abs(mc.player.getY()-s.y)>0.25&&tick>5&&!failed)check(false,"Steve detached vertically from native saddle tick="+tick+" playerY="+mc.player.getY()+" nativeY="+s.y);
  if(tick==70){check(Math.hypot(s.x-x,s.z-z)>2,"actual Epona moves under Minecraft forward input");mc.options.keyJump.setDown(true);}
  if(tick==71)mc.options.keyJump.setDown(false);
  if(tick==100){yaw=s.riderYaw;mc.options.keyRight.setDown(true);}
  if(tick==125){check(Math.abs(Math.IEEEremainder(s.riderYaw-yaw,360))>5,"native horse steers under Minecraft right input");mc.options.keyRight.setDown(false);mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);}
  if(tick==160){check(s.riding()&&!s.nativeCamera(),"Steve retains third-person riding view");mc.options.keyUp.setDown(false);mc.options.keyDown.setDown(true);}
  if(tick==200){mc.options.keyDown.setDown(false);}
  if(tick==260){action();log("requested native dismount");}
  if(tick==350){var id=mc.player.getUUID();mc.getSingleplayerServer().execute(()->{var p=mc.getSingleplayerServer().getPlayerList().getPlayer(id);check(p!=null&&!p.noPhysics,"server restores ordinary collision after dismount");});}
  if(tick==360){check(!s.riding()&&!s.nativePlayer()&&!mc.player.noPhysics,"G dismount finishes and restores Minecraft foot control");action();log("requested native remount");}
  if(tick==470){check(s.riding()&&s.nativePlayer()&&!s.nativeCamera(),"G remount uses original Epona interaction without Link camera takeover");
   var id=mc.player.getUUID();var position=new net.minecraft.world.phys.Vec3(s.x,s.y,s.z);
   mc.getSingleplayerServer().execute(()->{var p=mc.getSingleplayerServer().getPlayerList().getPlayer(id);check(p!=null&&p.noPhysics&&p.position().distanceTo(position)<0.25,"integrated server agrees with native saddle position: noPhysics="+(p!=null&&p.noPhysics)+" distance="+(p==null?-1:p.position().distanceTo(position)));});}
  if(tick==490)check(!failed,"DONE real Minecraft Epona riding, steering, camera and mount cycle");
 });}
}
