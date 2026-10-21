package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.phys.Vec3;

/** Original native Cucco pickup/release, real Minecraft jump/air travel and client/server landing. */
public final class CuccoProbe implements ClientModInitializer {
 private int tick,phase,since,which,samples,health,px,pz,by;private boolean done;private double startY,peak,offsetX,offsetZ,nativeX,nativeZ;
 private CompletableFuture<Void> pending;
 private static void report(String s){try{Files.writeString(Path.of("cucco-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 private static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
 private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
 private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
 private static int n(JsonObject s,String k){return s.get(k).getAsInt();}
 private static void keys(int bits)throws Exception{Files.writeString(Path.of("../game/cucco-key.txt"),""+bits);}
 private static void command(String s)throws Exception{Files.writeString(Path.of("../game/cucco-command.txt"),s);}
 private static void interact(){SkyLink.pushEvent(Proto.EV_NATIVE_INTERACT,0,0,0,0,0,0);}
 private void next(){phase++;since=tick;report("PHASE "+which+":"+phase);}
 private void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> task){var uuid=mc.player.getUUID();pending=new CompletableFuture<>();mc.getSingleplayerServer().execute(()->{try{task.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});}
 private void top()throws Exception{command("position "+nativeX+" "+((by+1)*40)+" "+nativeZ+" -90");}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
  try {
   if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
   var f=Path.of("../game/cucco-state.json");if(!Files.exists(f))return;JsonObject s;
   try{s=JsonParser.parseString(Files.readString(f)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
   ++tick;if(tick%20==0)report("STATE "+which+":"+phase+" "+s+" client="+mc.player.position()+" velocity="+mc.player.getDeltaMovement());
   if(tick-since>650)throw new IllegalStateException("Timeout "+which+":"+phase+" "+s);
   if(n(s,"health")<=0||n(s,"scene")!=0x52)throw new IllegalStateException("Unsafe health/scene "+s);
   if(SkyClient.sky().loading())return;
   if(phase==0&&tick>40&&b(s,"driving")){
    check(n(s,"age")==1&&Math.abs(d(s,"y")-d(s,"floor"))<2,"original child Kakariko entrance is on a safe native floor");
    health=n(s,"health");mc.player.getInventory().setSelectedSlot(8);job(mc,p->p.getInventory().setSelectedSlot(8));command("spawn");next();
   }else if(phase==1&&b(s,"bird")&&tick-since>15){interact();next();}
   else if(phase==2){
    if(!b(s,"held")&&tick-since>25&&(tick-since)%20==0)interact();
    if(b(s,"held")&&SkyClient.sky().cuccoHeld()&&tick-since>20){
     check(b(s,"parent"),"G picks up the original EnNiw Cucco through native carry logic");
     check(b(s,"driving")&&!SkyClient.sky().nativePlayer()&&b(s,"hidden"),"carried Cucco retains Steve controls and hides Link");
     check(mc.player.getActiveEffects().stream().noneMatch(e->e.getEffect().is(net.minecraft.world.effect.MobEffects.SLOW_FALLING)),"Cucco does not add a lingering Minecraft potion effect");
     startY=mc.player.getY();peak=startY;keys(1);next();
    }
   }else if(phase==3){
    peak=Math.max(peak,mc.player.getY());if(tick-since==2)keys(0);
    if(tick-since>45&&mc.player.onGround()){
     check(peak-startY>.9&&peak-startY<1.5,"carrying Cucco preserves the ordinary Minecraft jump height");
     check(n(s,"health")==health,"Cucco jump lands without damage");
     offsetX=mc.player.getX()-d(s,"x")/40;offsetZ=mc.player.getZ()-d(s,"z")/40;
     px=(int)Math.floor(mc.player.getX());pz=(int)Math.floor(mc.player.getZ());by=(int)Math.ceil(mc.player.getY()+16);
     nativeX=(px+.5-offsetX)*40;nativeZ=(pz+.5-offsetZ)*40;
     job(mc,p->{for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++)p.level().setBlock(new BlockPos(px+dx,by,pz+dz),Blocks.STONE.defaultBlockState(),3);});next();
    }
   }else if(phase==4&&tick-since>5){top();next();}
   else if(phase==5&&b(s,"driving")&&mc.player.onGround()&&tick-since>20){
    check(Math.abs(mc.player.getY()-(by+1))<.1&&b(s,"held"),"Steve and carried Cucco stand on the real placed-block test platform");keys(4);next();
   }else if(phase==6){
    if(!mc.player.onGround()&&mc.player.getY()<by+.95){keys(0);samples=0;next();}
   }else if(phase==7){
    if(!mc.player.onGround()){
     ++samples;
     if(!b(s,"held")||!SkyClient.sky().cuccoHeld()||!b(s,"hidden")||SkyClient.sky().nativePlayer())throw new IllegalStateException("Cucco/presentation dropped during descent "+s);
     if(samples>4&&(mc.player.getDeltaMovement().y<-.050001||d(s,"fall")>1))throw new IllegalStateException("Native descent or fall-distance limit failed "+s);
     if(which==1&&samples==40){interact();next();}
    }else if(which==0&&samples>40){
     check(samples>250,"actual held-Cucco fall traverses more than sixteen blocks at original slow descent");next();
    }
   }else if(phase==8){
    if(which==0&&tick-since>15){
     check(n(s,"health")==health&&d(s,"fall")==0,"high Cucco landing clears native fall distance and prevents fall damage");
     var pos=mc.player.position();job(mc,p->{
      check(p.position().distanceTo(pos)<.15,"actual client/server agree on held-Cucco landing");
      check(PlayerBridge.sky(p).cuccoHeld(),"integrated server receives the carried-Cucco flag");
      var raw=NativeState.read();var buf=new net.minecraft.network.RegistryFriendlyByteBuf(io.netty.buffer.Unpooled.buffer(),p.level().getServer().registryAccess());
      raw.write(buf);var round=NativeState.read(buf);buf.release();check(round.sky().cuccoHeld()&&round.valid(),"public multiplayer codec retains Cucco state without asset paths");
      var guest=new ServerPlayer(p.level().getServer(),p.level(),new com.mojang.authlib.GameProfile(UUID.randomUUID(),"CuccoGuest"),net.minecraft.server.level.ClientInformation.createDefault());
      var other=new ServerPlayer(p.level().getServer(),p.level(),new com.mojang.authlib.GameProfile(UUID.randomUUID(),"OtherGuest"),net.minecraft.server.level.ClientInformation.createDefault());
      try{PlayerBridge.accept(guest,round);var absent=NativeState.read();absent.sky().flags&=~Proto.SKY_CUCCO;PlayerBridge.accept(other,absent);
       check(PlayerBridge.sky(guest).cuccoHeld()&&!PlayerBridge.sky(other).cuccoHeld()&&PlayerBridge.sky(p).cuccoHeld(),"server guest state applies Cucco only to its carrier and leaves the host unchanged");
      }finally{PlayerBridge.remove(guest.getUUID());PlayerBridge.remove(other.getUUID());}
     });which=1;top();phase=5;since=tick;
    }else if(which==1&&!b(s,"held")&&!SkyClient.sky().cuccoHeld()){
     check(!b(s,"parent"),"G releases the actual Cucco during flight and clears its bridge flag");samples=0;next();
    }
   }else if(phase==9){
    if(!mc.player.onGround()){
     ++samples;if(samples==5)check(mc.player.getDeltaMovement().y<-.2,"dropping Cucco restores ordinary downward acceleration immediately");
    }else if(tick-since>12){
     check(!b(s,"held")&&!SkyClient.sky().cuccoHeld(),"slow fall stays off after the released Cucco lands");next();
    }
   }else if(phase==10&&tick-since>20){
    check(n(s,"health")<health&&n(s,"health")>0,"remaining high fall after release uses original Zelda fall damage");
    job(mc,p->{for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++)p.level().setBlock(new BlockPos(px+dx,by,pz+dz),Blocks.AIR.defaultBlockState(),3);});
    keys(0);done=true;report("DONE original Cucco carry, jump, native slow descent, safe landing, midair release and guest isolation");mc.stop();
   }
  }catch(Throwable e){done=true;try{keys(0);}catch(Exception ignored){}report("FAIL "+e);e.printStackTrace();mc.stop();}
 });}
}
