package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
/** Actual forwarded Shift/Space/W, never direct player key bindings. */
public final class VaultInputProbe implements ClientModInitializer {
 private int tick,phase,since,which,samples;private boolean done,sawVault;private double maxY;private java.util.concurrent.CompletableFuture<Void> pending;
 private static void report(String s)throws Exception{Files.writeString(Path.of("vault-input-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
 private static void keys(int bits)throws Exception{Files.writeString(Path.of("../game/vault-key.txt"),""+bits);}
 private static void command(String s)throws Exception{Files.writeString(Path.of("../game/vault-command.txt"),s);}
 private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
 private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
 private void next()throws Exception{phase++;since=tick;report("PHASE "+which+":"+phase);}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
  try {
   if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
   var f=Path.of("../game/vault-state.json");if(!Files.exists(f))return;JsonObject s;
   try{s=JsonParser.parseString(Files.readString(f)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
   ++tick;if(tick%10==0)report("STATE "+which+":"+phase+" "+s+" client="+mc.player.position()+" shift="+mc.player.isShiftKeyDown());
   if(tick-since>400)throw new IllegalStateException("Timeout "+which+":"+phase+" "+s);
   if(SkyClient.sky().loading()&&!b(s,"vault"))return;
   if(phase==0&&tick>40&&b(s,"driving")){keys(0);command("position 1035 260 600 90");next();}
   else if(phase==1&&tick-since>35&&b(s,"driving")){keys(4);next();}
   else if(phase==2&&tick-since>24){keys(0);next();}
   else if(phase==3&&tick-since>20){
    if(s.get("ledge").getAsInt()<1||Math.abs(d(s,"rise")-60)>2)throw new IllegalStateException("Not facing original fence "+s);
    report("READY "+which+" "+s);keys(which==0||which==4||which==6?2:0);
    if(which==4||which==5){
     int w=SkyClient.sky().worldId,x=(int)Math.floor(1005/40.0+(w%64)*2048),z=(int)Math.floor(600/40.0+(w/64)*2048);
     boolean roof=which==4;pending=new java.util.concurrent.CompletableFuture<>();var uuid=mc.player.getUUID();
     mc.getSingleplayerServer().execute(()->{try{var player=mc.getSingleplayerServer().getPlayerList().getPlayer(uuid);
      for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++)player.level().setBlock(new net.minecraft.core.BlockPos(x+dx,9,z+dz),(roof?net.minecraft.world.level.block.Blocks.STONE:net.minecraft.world.level.block.Blocks.AIR).defaultBlockState(),3);
      pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
    }
    next();
   }else if(phase==4&&tick-since>(which==0||which==4||which==6?15:2)){
    maxY=d(s,"y");samples=0;sawVault=false;keys(which==3?7:which==5?1:3);next();
   }else if(phase==5){
    sawVault|=b(s,"vault");if(b(s,"vault")){samples++;if(which==3)keys(2);if(!b(s,"hidden")||SkyClient.sky().nativeCamera())throw new IllegalStateException("Presentation failed "+s);}
    maxY=Math.max(maxY,d(s,"y"));
    if(tick-since==(which==2?1:which==6?40:5))keys(which==3&&!sawVault?6:which==5?0:2);
    if(tick-since>45&&b(s,"driving")){
     keys(0);report("RESULT case="+which+" vault="+sawVault+" samples="+samples+" maxY="+maxY+" "+s);
     if(which<4||which==6){
      if(!sawVault||samples<3||Math.abs(d(s,"y")-320)>2||d(s,"x")<1000||d(s,"x")>1010)throw new IllegalStateException("Forwarded input did not vault case "+which);
      report("PASS forwarded vault case "+which+" reaches actual fence top with hidden Link and Minecraft camera");
      if(Math.hypot(Math.hypot(d(s,"x")-d(s,"mcX"),d(s,"z")-d(s,"mcZ")),d(s,"y")-d(s,"mcY"))>1||s.get("health").getAsInt()!=160)throw new IllegalStateException("Attachment/health failed "+s);
      int caseId=which;var pos=mc.player.position();var uuid=mc.player.getUUID();pending=new java.util.concurrent.CompletableFuture<>();
      mc.getSingleplayerServer().execute(()->{try{if(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid).position().distanceTo(pos)>.15)throw new IllegalStateException("Client/server disagreement");report("PASS attached and damage-free client/server handoff case "+caseId);pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
     }else{
      if(sawVault||maxY<265||Math.abs(d(s,"y")-260)>2)throw new IllegalStateException("Ordinary jump fallback failed case "+which);
      report("PASS "+(which==4?"placed ceiling rejects vault and permits ordinary jump":"Space without crouching retains ordinary jump"));
     }
     if(++which<7){command("position 1035 260 600 90");phase=1;since=tick;}else{done=true;report("DONE forwarded keyboard cases");mc.stop();}
    }
   }
  }catch(Throwable e){done=true;try{keys(0);report("FAIL "+e);}catch(Exception ignored){}e.printStackTrace();mc.stop();}
 });}
}
