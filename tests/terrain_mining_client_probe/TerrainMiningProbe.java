package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.client.item.ItemViewConfig;
import dev.sohcraft.world.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.core.*;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.level.*;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.phys.*;

/** Exercises live original geometry, actual settings buttons, native rendering and real server masks. */
public final class TerrainMiningProbe implements ClientModInitializer {
 int tick,phase,since,cuts,health;boolean done,sawCracks,holeChecked;CompletableFuture<Void> pending;
 BlockPos cell,build;SkyRay.Hit hit;Vec3 initial;double originalY;int initialTeleport,restartPhase;
 static void report(String text){try{Files.writeString(Path.of("terrain-client.log"),text+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 static void check(boolean ok,String text){if(!ok)throw new IllegalStateException(text);report("PASS "+text);}
 static double d(JsonObject s,String key){return s.get(key).getAsDouble();}
 static boolean b(JsonObject s,String key){return s.get(key).getAsBoolean();}
 void next(){phase++;since=tick;report("PHASE "+phase);}
 void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> action){pending=mc.getSingleplayerServer().submit(()->{action.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID()));return null;});}
 void press(Minecraft mc,String prefix){var screen=new TerrainMiningScreen(null);mc.gui.setScreen(screen);
  var button=screen.children().stream().filter(c->c instanceof net.minecraft.client.gui.components.Button bt&&bt.getMessage().getString().startsWith(prefix)).map(c->(net.minecraft.client.gui.components.Button)c).findFirst().orElseThrow();
  check(button.active,"actual host settings button is available: "+prefix);button.onPress(new net.minecraft.client.input.KeyEvent(40,13,0));
 }
 void pick(Minecraft mc){mc.hitResult=new SkyClip.SoHHitResult(new Vec3(hit.x(),hit.y(),hit.z()),Direction.UP,cell,hit);}
 void restart(Minecraft mc,int next) throws Exception {
    var saved=new JsonObject();saved.addProperty("phase",next);saved.addProperty("x",cell.getX());saved.addProperty("y",cell.getY());saved.addProperty("z",cell.getZ());
    saved.addProperty("buildX",build.getX());saved.addProperty("buildY",build.getY());saved.addProperty("buildZ",build.getZ());saved.addProperty("originalY",originalY);saved.addProperty("health",health);
    Files.writeString(Path.of("terrain-restart.json"),saved.toString());report("RESTART_READY "+next);done=true;mc.stop();
 }
 @Override public void onInitializeClient(){
  try{if(Files.exists(Path.of("terrain-restart.json"))){var v=JsonParser.parseString(Files.readString(Path.of("terrain-restart.json"))).getAsJsonObject();phase=v.get("phase").getAsInt();cell=new BlockPos(v.get("x").getAsInt(),v.get("y").getAsInt(),v.get("z").getAsInt());build=new BlockPos(v.get("buildX").getAsInt(),v.get("buildY").getAsInt(),v.get("buildZ").getAsInt());originalY=v.get("originalY").getAsDouble();health=v.get("health").getAsInt();}}catch(Exception error){throw new RuntimeException(error);}
  ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(done||mc.player==null||mc.level==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
  try{
   if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
   var file=Path.of("../game/terrain-state.json");if(!Files.exists(file))return;
   JsonObject s;try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
   ++tick;int e=tick-since;if(tick%80==0)report("STATE "+phase+" "+s+" mc="+mc.player.position()+" policy="+SkyDig.policy(mc.level));
   if(e>1800)throw new IllegalStateException("Timeout phase "+phase+" "+s);
   if(d(s,"health")<=0)throw new IllegalStateException("Native health lost "+s);
   if(phase==0&&tick>60&&b(s,"driving")){
    initial=mc.player.position();health=(int)d(s,"health");initialTeleport=(int)d(s,"teleport");
    check((int)d(s,"scene")==0x52&&Math.abs(d(s,"y")-d(s,"floor"))<2,"original Kakariko entrance starts on a safe floor");
    check(!SkyDig.policy(mc.level).enabled(),"new Minecraft world starts with terrain mining OFF");
    check(ItemViewConfig.get("bow",dev.sohcraft.item.ItemViewSettings.View.FIRST_PERSON).scale()==1.25f,"missing personal config uses bundled edited item transforms in the real client");
    for(double dx:new double[]{1.5,2.5,-1.5,-2.5})for(double dz:new double[]{0,1,-1}) {
     var from=initial.add(dx,2,dz);var test=SkyClip.cast(from,from.add(0,-4,0));
     if(test!=null&&test.tri().diggable&&test.ny()>.99&&Math.abs(test.y()-initial.y)<.2){hit=test;break;}
    }
    if(hit==null)throw new IllegalStateException("No nearby original floor for mining");
    int[] c=SkyRay.surfaceCell(hit);cell=new BlockPos(c[0],c[1],c[2]);originalY=hit.y();build=cell.offset(5,2,3);
    check(mc.level.getBlockState(cell).isAir(),"mining target is original Zelda geometry rather than a Minecraft block");
    Files.writeString(Path.of("../game/terrain-command.txt"),"probe "+(cell.getX()+.5)+" "+(cell.getY()+.5)+" "+(cell.getZ()+.5));
    pick(mc);check(!SkyDigClient.attack(mc),"client refuses original terrain mining while disabled");
    job(mc,p->{SkyDig.open(p,SkyClient.sky().worldId,cell,hit.tri().material);p.level().setBlockAndUpdate(build,Blocks.OBSIDIAN.defaultBlockState());});next();
   }else if(phase==1&&e>15){
    check(!SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)&&d(s,"dugSections")==0,"server independently rejects mining while OFF");
    check(Math.abs(d(s,"probeFloor")-originalY*40)<2,"native original floor query agrees before mining");
    press(mc,"Mine Zelda terrain:");next();
   }else if(phase==2&&SkyDig.policy(mc.level).enabled()&&e>10){
    check(true,"actual settings toggle synchronizes ON from server to client");mc.gui.setScreen(null);
    double dx=cell.getX()+.5-initial.x,dz=cell.getZ()+.5-initial.z;
    double pitch=Math.toDegrees(Math.atan2(mc.player.getEyeY()-originalY,Math.hypot(dx,dz)));
    Files.writeString(Path.of("../game/terrain-command.txt"),"aim "+Math.toDegrees(Math.atan2(-dx,dz))+" "+pitch);
    job(mc,p->{p.setGameMode(GameType.SURVIVAL);p.getInventory().clearContent();});next();
   }else if(phase==3){
    if(e==25){
     check(mc.hitResult instanceof SkyClip.SoHHitResult,"real Minecraft crosshair selects original Zelda geometry");
     var target=((SkyClip.SoHHitResult)mc.hitResult).hit;var targetCell=SkyRay.surfaceCell(target);
     check(cell.equals(new BlockPos(targetCell[0],targetCell[1],targetCell[2])),"actual view aims at the intended terrain cell");
     mc.mouseHandler.onButton(mc.getWindow().handle(),new net.minecraft.client.input.MouseButtonInfo(1,0),1);
     check(mc.options.keyAttack.isDown(),"actual linked mouse handler holds the attack control");
    }
    if(d(s,"decals")>0)sawCracks=true;
    if(SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)){mc.mouseHandler.onButton(mc.getWindow().handle(),new net.minecraft.client.input.MouseButtonInfo(1,0),0);next();}
    if(e%80==0)report("INPUT key="+mc.options.keyAttack.isDown()+" grabbed="+mc.mouseHandler.isMouseGrabbed()+" hit="+mc.hitResult+" preview="+SkyDigClient.preview());
   }else if(phase==4&&d(s,"dugSections")>0&&d(s,"cutDraws")>0&&e>25){
    if(!holeChecked){
    cuts=(int)d(s,"cutDraws");check(sawCracks,"mining progress sends actual depth-tested crack geometry to native SoH");
    check(b(s,"probeDug"),"server chunk mask reaches native scene cutouts");
    check(Math.abs(d(s,"probeFloor")-cell.getY()*40)<2,"native floor collision uses the excavated boundary below the original ground");
    var ray=SkyClip.cast(new Vec3(cell.getX()+.5,originalY+1,cell.getZ()+.5),new Vec3(cell.getX()+.5,originalY-.4,cell.getZ()+.5));
    check(ray==null,"Minecraft exact collision no longer contains the removed original floor");
    check(mc.level.getBlockState(cell).isAir(),"mining does not replace native terrain with permanent Minecraft blocks");
    report("READY_HOLE "+s);holeChecked=true;
    }
    if(!Files.deleteIfExists(Path.of("terrain-advance.txt")))return;
    job(mc,p->p.teleportTo(cell.getX()+.5,originalY+.1,cell.getZ()+.5));next();
   }else if(phase==5&&e>50){
    check(mc.player.getY()<originalY-.4&&mc.player.getY()>=cell.getY()-.05,"Steve actually falls into the opening and lands on its virtual floor");
    check(Math.abs(d(s,"y")-mc.player.getY()*40)<3,"Link and Steve stay attached inside the mined hole");
    press(mc,"Mine Zelda terrain:");next();
   }else if(phase==6&&!SkyDig.policy(mc.level).enabled()&&e>10){
    mc.gui.setScreen(null);check(SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)&&d(s,"dugSections")>0,"turning mining OFF keeps the existing visible, collidable hole");
    job(mc,p->p.level().getServer().saveEverything(false,true,true));next();
   }else if(phase==7&&e>10){
    check(Files.exists(Path.of("saves/SoHCraft/level.dat")),"real Minecraft world saves mining policy and chunk mask data");
    press(mc,"Reset mined Zelda terrain");next();
   }else if(phase==8&&SkyDig.policy(mc.level).generation()==1&&d(s,"dugSections")==0&&e>45){
    mc.gui.setScreen(null);check(!SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell),"reset generation invalidates prior masks on the real client");
    check(mc.level.getBlockState(build).is(Blocks.OBSIDIAN),"reset preserves a separately placed Minecraft block");
    check(Math.abs(d(s,"probeFloor")-originalY*40)<2,"reset restores native original floor collision");
    check(d(s,"teleport")>initialTeleport&&mc.player.getY()>=originalY-.05,"reset safely lifts a player inside the hole through the normal server teleport");
    check(!SkyDig.policy(mc.level).enabled(),"reset preserves the OFF toggle");next();
   }else if(phase==9&&e>25&&b(s,"driving")){
    check(d(s,"cutDraws")==cuts||d(s,"dugSections")==0,"original native scene stops cutting after reset");
    check((int)d(s,"health")==health,"mining, falling one block and reset preserve Zelda health");
    check(d(s,"decals")==0,"released mining cracks disappear");
    job(mc,p->p.level().getServer().saveEverything(false,true,true));report("PASS actual Zelda terrain mining/reset, item defaults and placed-block preservation");next();
   }else if(phase==10&&e>15){restart(mc,20);}
   else if(phase==20&&tick>60&&b(s,"driving")){
    check(SkyDig.policy(mc.level).generation()==1&&!SkyDig.policy(mc.level).enabled(),"reset generation and OFF toggle survive a full Minecraft restart");
    check(!SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)&&d(s,"dugSections")==0,"restored original terrain remains intact after restart");
    check(mc.level.getBlockState(build).is(Blocks.OBSIDIAN),"placed block survives reset plus world save/restart");
    Files.writeString(Path.of("../game/terrain-command.txt"),"probe "+(cell.getX()+.5)+" "+(cell.getY()+.5)+" "+(cell.getZ()+.5));
    job(mc,p->{SkyDig.configure(p,true,false);SkyDig.open(p,SkyClient.sky().worldId,cell,Proto.DIG_DIRT);});next();
   }else if(phase==21&&SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)&&d(s,"dugSections")>0&&e>30){
    check(SkyDig.policy(mc.level).enabled(),"mining can be enabled again after restoration and restart");
    job(mc,p->p.level().getServer().saveEverything(false,true,true));next();
   }else if(phase==22&&e>15){restart(mc,30);}
   else if(phase==30&&tick>60&&b(s,"driving")&&d(s,"dugSections")>0){
    check(SkyDig.policy(mc.level).enabled()&&SkyDig.policy(mc.level).generation()==1,"enabled policy survives restart");
    check(SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell),"actual saved mining mask reloads and reopens native geometry after restart");
    job(mc,p->{SkyDig.markDug(p.level(),SkyClient.sky().worldId,cell.offset(256,0,0));p.level().getServer().saveEverything(false,true,true);});next();
   }else if(phase==31&&e>15){
    press(mc,"Reset mined Zelda terrain");next();
   }else if(phase==32&&SkyDig.policy(mc.level).generation()==2&&d(s,"dugSections")==0&&e>35){
    check(SkyDig.policy(mc.level).enabled(),"reset also preserves the ON toggle");
    job(mc,p->p.level().getServer().saveEverything(false,true,true));next();
   }else if(phase==33&&e>15){restart(mc,40);}
   else if(phase==40&&tick>60&&b(s,"driving")){
    check(SkyDig.policy(mc.level).generation()==2&&!SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell),"a second reset remains restored across process restart");
    job(mc,p->{var far=cell.offset(256,0,0);var raw=p.level().getChunkAt(far).getAttached(SkyDig.DUG);
        check(raw!=null&&raw.generation()==1,"unwatched distant chunk retains its older saved mask for the generation test");
        check(!SkyDig.isDug(p.level(),SkyClient.sky().worldId,far),"reset invalidates a previously unloaded client chunk when it loads later");});next();
   }else if(phase==41&&e>15){
    check(mc.level.getBlockState(build).is(Blocks.OBSIDIAN),"placed Minecraft build remains unchanged through all resets and restarts");
    check(d(s,"health")==health,"restart and terrain recovery preserve Zelda health");
    report("DONE actual mining/reset/defaults and three real Minecraft restart/persistence checks");done=true;
   }
  }catch(Throwable error){done=true;mc.options.keyAttack.setDown(false);report("FAIL "+error);error.printStackTrace();}
 });}
}
