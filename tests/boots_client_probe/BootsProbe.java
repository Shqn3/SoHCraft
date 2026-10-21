package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import dev.sohcraft.player.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.client.Minecraft;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.phys.Vec3;

/** Native equipped boots, real local/integrated-server air and water movement. Disposable geometry. */
public final class BootsProbe implements ClientModInitializer {
 private int tick,phase,since,px,pz,by,health,hoverSamples,waterTicks;private boolean done;
 private double offsetX,offsetZ,nativeX,nativeZ,startX,normalDistance,hoverY,wetX,wetY,wetZ,wetFloor;
 private CompletableFuture<Void> pending;
 private static void report(String s){try{Files.writeString(Path.of("boots-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 private static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
 private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
 private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
 private static int n(JsonObject s,String k){return s.get(k).getAsInt();}
 private static void keys(int bits)throws Exception{Files.writeString(Path.of("../game/boots-key.txt"),""+bits);}
 private static void command(String s)throws Exception{Files.writeString(Path.of("../game/boots-command.txt"),s);}
 private void next(){phase++;since=tick;report("PHASE "+phase);}
 private void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> task){var uuid=mc.player.getUUID();pending=new CompletableFuture<>();mc.getSingleplayerServer().execute(()->{try{task.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});}
 private void top()throws Exception{command("position "+nativeX+" "+((by+1)*40)+" "+nativeZ+" -90");}
 private static NativeState bootsState(NativeState raw,int boots) {
  var a=raw.inventory();var inv=new InventorySnapshot(a.session(),a.revision(),a.selectedItem(),a.age(),a.dungeon(),
   (a.equipment()&0x0fffffff)|(boots<<28),a.upgrades(),a.quest(),a.rupees(),a.magic(),a.counts(),a.slots(),"",a.buttons(),a.ammo(),a.consumeAck(),a.profileKey());
  var sky=new SkyLink.SkyState();sky.flags=Proto.SKY_IN_GAME;sky.health=raw.sky().health;sky.maxHealth=raw.sky().maxHealth;
  sky.healthSession=raw.sky().healthSession;sky.healthRevision=raw.sky().healthRevision;
  return new NativeState(inv,sky,raw.actors());
 }
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
  try {
   if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
   var file=Path.of("../game/boots-state.json");if(!Files.exists(file))return;JsonObject s;
   try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
   ++tick;var p=mc.player;boolean hovering=((BootsAccess)p).sohcraft$hovering();
   if(tick%10==0)report("STATE "+phase+" "+s+" client="+p.position()+" v="+p.getDeltaMovement()+" ground="+p.onGround()+" water="+p.isInWater()+" hover="+hovering);
   if(tick-since>500)throw new IllegalStateException("Timeout "+phase+" "+s);
   if(n(s,"health")<=0||(n(s,"scene")!=0x52&&!(phase>=24&&n(s,"scene")==5)))throw new IllegalStateException("Unsafe health/scene "+s);
   if(SkyClient.sky().loading())return;
   if(phase==0&&tick>50&&b(s,"driving")){
    check(n(s,"age")==0&&Math.abs(d(s,"y")-d(s,"floor"))<2,"original adult Kakariko entrance is on a safe native floor");
    p.getInventory().setSelectedSlot(8);job(mc,sp->sp.getInventory().setSelectedSlot(8));
    offsetX=p.getX()-d(s,"x")/40;offsetZ=p.getZ()-d(s,"z")/40;
    px=(int)Math.floor(p.getX());pz=(int)Math.floor(p.getZ());by=(int)Math.ceil(p.getY()+12);
    nativeX=(px+.5-offsetX)*40;nativeZ=(pz+.5-offsetZ)*40;
    job(mc,sp->{for(int dx=-4;dx<=4;dx++)for(int dz=-4;dz<=4;dz++)sp.level().setBlock(new BlockPos(px+dx,by,pz+dz),Blocks.STONE.defaultBlockState(),3);});next();
   }else if(phase==1&&tick-since>10){top();next();}
   else if(phase==2&&tick-since>25&&b(s,"driving")&&p.onGround()){
    check(ZeldaBoots.equipped(p)==BootsMotion.KOKIRI,"normal boots arrive from native equipped inventory");startX=p.getX();keys(4);next();
   }else if(phase==3&&tick-since==15){keys(0);normalDistance=p.getX()-startX;check(normalDistance>1,"normal boots walk using forwarded W input");command("equip 2");next();}
   else if(phase==4&&tick-since>10&&ZeldaBoots.equipped(p)==2){
    check(n(s,"boots")==2&&n(s,"nativeBoots")==1,"Iron Boots equip through original Zelda equipment APIs");top();next();
   }else if(phase==5&&tick-since>25&&b(s,"driving")&&p.onGround()){startX=p.getX();keys(4);next();}
   else if(phase==6&&tick-since==15){
    keys(0);double distance=p.getX()-startX;check(distance>.25&&distance<normalDistance*.7,"Iron Boots slow dry walking without replacing Minecraft armor");command("equip 3");next();
   }else if(phase==7&&tick-since>10&&ZeldaBoots.equipped(p)==3){top();next();}
   else if(phase==8&&tick-since>25&&b(s,"driving")&&p.onGround()){
    check(n(s,"boots")==3&&n(s,"nativeBoots")==2,"Hover Boots equip through original Zelda equipment APIs");keys(4);hoverSamples=0;hoverY=p.getY();next();
   }else if(phase==9){
    if(hovering){hoverSamples++;if(hoverSamples==1)keys(0);
     if(Math.abs(p.getY()-hoverY)>.1||Math.abs(p.getDeltaMovement().y)>.00001)throw new IllegalStateException("Hover did not support actual movement");
     if(hoverSamples==10){check(b(s,"hidden")&&b(s,"driving")&&!SkyClient.sky().nativePlayer(),"Hover Boots retain Steve control and hide Link");check(d(s,"fall")<1&&(n(s,"flags")&Proto.MC_HOVERING)!=0,"active hover support reaches native fall-damage tracking");}
    }else if(hoverSamples>0&&p.getDeltaMovement().y<-.1){
     check(hoverSamples>=17&&hoverSamples<=20,"walking off real placed blocks hovers for nineteen ticks then falls");
     check(d(s,"fall")<30,"native fall starts at the hover expiry height");next();
    }
   }else if(phase==10&&p.onGround()&&tick-since>25){
    check(!hovering,"hover expires and stays off until landing");top();next();
   }else if(phase==11&&tick-since>25&&b(s,"driving")&&p.onGround()){keys(4);next();}
   else if(phase==12&&hovering){keys(0);check(true,"landing recharges Hover Boots for the next ledge");command("equip 1");next();}
   else if(phase==13&&ZeldaBoots.equipped(p)==1&&p.getDeltaMovement().y<-.15){
    check(!hovering,"removing Hover Boots midair restores gravity immediately");command("equip 3");next();
   }else if(phase==14&&ZeldaBoots.equipped(p)==3&&tick-since>8){
    check(!hovering&&p.getDeltaMovement().y<-.2,"equipping Hover Boots in midair cannot recharge or arrest an existing fall");next();
   }else if(phase==15&&p.onGround()&&tick-since>25){command("equip 2");next();}
   else if(phase==16&&tick-since>10&&ZeldaBoots.equipped(p)==2){
    px+=12;by=(int)Math.ceil(p.getY()+4);nativeX=(px+.5-offsetX)*40;nativeZ=(pz+.5-offsetZ)*40;
    job(mc,sp->{for(int dx=-3;dx<=3;dx++)for(int dz=-3;dz<=3;dz++)for(int dy=0;dy<=8;dy++)
      sp.level().setBlock(new BlockPos(px+dx,by+dy,pz+dz),dy==0||Math.abs(dx)==3||Math.abs(dz)==3?Blocks.STONE.defaultBlockState():dy<=7?Blocks.WATER.defaultBlockState():Blocks.AIR.defaultBlockState(),3);});next();
   }else if(phase==17&&tick-since>10){command("tunic 3");next();}
   else if(phase==18&&tick-since>10){command("position "+nativeX+" "+((by+5.5)*40)+" "+nativeZ+" -90");next();}
   else if(phase==19&&tick-since>15&&b(s,"driving")&&p.isInWater()&&p.getDeltaMovement().y<-.02){
    check(p.getDeltaMovement().y<-.02&&!p.isSwimming(),"Iron Boots sink through real Minecraft water in an upright pose");
    check(!p.isPushedByFluid(),"Iron Boots resist Minecraft water currents");health=n(s,"health");keys(1);waterTicks=0;next();
   }else if(phase==20){
    ++waterTicks;if(waterTicks<20&&p.getDeltaMovement().y>0.0001)throw new IllegalStateException("Space made Iron Boots float");
    if(p.onGround()&&waterTicks>20){keys(0);check(true,"holding Space cannot swim upward and Iron Boots reach the pool floor");
     check(n(s,"health")==health&&d(s,"fall")==0,"underwater sinking does not accumulate Zelda fall damage");
     check(p.getAirSupply()==p.getMaxAirSupply(),"Zora Tunic still supplies underwater breathing");startX=p.getX();keys(4);next();}
   }else if(phase==21&&tick-since==10){
    keys(0);check(p.onGround()&&p.getX()-startX>.3&&!p.isSwimming(),"Iron Boots walk along the underwater floor using W");
    var pos=p.position();job(mc,sp->{check(sp.position().distanceTo(pos)<.3,"client and integrated server agree on underwater walking");
     check(ZeldaBoots.equipped(sp)==2&&!sp.isPushedByFluid(),"server independently receives and applies Iron Boots");
     var raw=NativeState.read();var buf=new net.minecraft.network.RegistryFriendlyByteBuf(io.netty.buffer.Unpooled.buffer(),sp.level().getServer().registryAccess());raw.write(buf);var round=NativeState.read(buf);buf.release();
     check(round.valid()&&((round.inventory().equipment()>>>28)&15)==2,"public multiplayer codec preserves equipped boots without asset paths");
     var guest=new ServerPlayer(sp.level().getServer(),sp.level(),new com.mojang.authlib.GameProfile(UUID.randomUUID(),"IronGuest"),net.minecraft.server.level.ClientInformation.createDefault());
     var other=new ServerPlayer(sp.level().getServer(),sp.level(),new com.mojang.authlib.GameProfile(UUID.randomUUID(),"HoverGuest"),net.minecraft.server.level.ClientInformation.createDefault());
     try{PlayerBridge.accept(guest,bootsState(round,1));PlayerBridge.accept(other,bootsState(round,3));
      check(ZeldaBoots.equipped(guest)==1&&ZeldaBoots.equipped(other)==3&&ZeldaBoots.equipped(sp)==2,"guest boots remain separate from each other and the host");
     }finally{PlayerBridge.remove(guest.getUUID());PlayerBridge.remove(other.getUUID());}
    });command("equip 1");hoverY=p.getY();next();
   }else if(phase==22&&ZeldaBoots.equipped(p)==1&&tick-since>10){keys(1);next();}
   else if(phase==23&&tick-since==25){keys(0);
    check(p.getY()>hoverY+.5&&p.getDeltaMovement().y>0,"removing Iron Boots restores Space swimming upward");
    check(p.isPushedByFluid(),"removing Iron Boots restores normal water-current response");
    check(p.getActiveEffects().isEmpty(),"boots leave no Minecraft potion effects");command("water");next();
   }else if(phase==24&&n(s,"scene")==5&&s.has("wetX")&&tick-since>25){
    wetX=d(s,"wetX");wetY=d(s,"wetY");wetZ=d(s,"wetZ");wetFloor=d(s,"wetFloor");
    check(d(s,"wetSurface")-wetFloor>180,"original Water Temple water has a verified submerged native floor");command("equip 2");next();
   }else if(phase==25&&tick-since>10&&ZeldaBoots.equipped(p)==2){command("position "+wetX+" "+wetY+" "+wetZ+" -90");next();}
   else if(phase==26&&tick-since>20&&b(s,"driving")&&p.isInWater()&&p.getDeltaMovement().y<-.02){
    check(mc.level.getFluidState(p.blockPosition()).isEmpty()&&!Double.isNaN(dev.sohcraft.world.SkyWater.surfaceAt(p.blockPosition().getX(),p.blockPosition().getZ())),"real Zelda WaterGrid supplies immersion without placed Minecraft water");
    check(!p.isSwimming()&&!SkyClient.sky().nativePlayer()&&b(s,"hidden"),"Iron Boots retain upright Steve control and hidden Link in original Water Temple water");health=n(s,"health");keys(1);next();
   }else if(phase==27&&p.onGround()&&tick-since>20){keys(0);
    check(Math.abs(p.getY()*40-wetFloor)<8,"Iron Boots sink onto the original Zelda underwater collision floor with the capsule footprint");
    check(n(s,"health")==health&&d(s,"fall")==0,"native-water sinking avoids Zelda fall damage while Space is held");startX=p.getX();keys(4);next();
   }else if(phase==28&&tick-since==8){keys(0);
    check(p.getX()-startX>.2&&p.onGround(),"Iron Boots walk over original submerged Zelda terrain");hoverY=p.getY();command("equip 1");next();
   }else if(phase==29&&tick-since>10&&ZeldaBoots.equipped(p)==1){keys(1);next();}
   else if(phase==30&&tick-since==20){keys(0);
    check(p.getY()>hoverY+.5,"normal boots restore upward swimming in original Zelda water");
    done=true;report("DONE native equipment, dry walking, hover duration/expiry/rearm/removal, Minecraft and original Zelda water, iron sinking/bottom walking/swimming recovery and guest isolation");mc.stop();
   }
  }catch(Throwable e){done=true;try{keys(0);}catch(Exception ignored){}report("FAIL "+e);e.printStackTrace();mc.stop();}
 });}
}
