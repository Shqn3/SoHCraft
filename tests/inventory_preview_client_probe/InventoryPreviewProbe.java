package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.ZeldaItems;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.client.CameraType;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.item.*;

/** Actual Zelda J/page controls and Minecraft skin/equipment capture on a private bridge. */
public final class InventoryPreviewProbe implements ClientModInitializer {
 int tick,phase,since,draws,faces,health,age;boolean done;CompletableFuture<Void> pending;
 static void report(String s){try{Files.writeString(Path.of("inventory-preview-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
 static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
 static int n(JsonObject s,String k){return s.get(k).getAsInt();}
 static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
 static void command(String s)throws Exception{Files.writeString(Path.of("../game/inventory-preview-command.txt"),s);}
 static boolean advance()throws Exception{return Files.deleteIfExists(Path.of("inventory-preview-advance.txt"));}
 static void inventory(){SkyLink.pushEvent(Proto.EV_NATIVE_INVENTORY,0,0,0,0,0,0);}
 void next(){phase++;since=tick;report("PHASE "+phase);}
 void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> work){var uuid=mc.player.getUUID();pending=new CompletableFuture<>();mc.getSingleplayerServer().execute(()->{try{work.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});}
 public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
  if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
  try{
   if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
   var file=Path.of("../game/inventory-preview-state.json");if(!Files.exists(file))return;
   JsonObject s;try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
   ++tick;int e=tick-since;if(tick%60==0)report("STATE "+phase+" "+s+" armor="+mc.player.getItemBySlot(EquipmentSlot.CHEST)+" skyFlags="+SkyClient.sky().flags);
   if(e>2400)throw new IllegalStateException("Timeout phase "+phase+" "+s);
   if(n(s,"health")<=0)throw new IllegalStateException("Native health lost "+s);
   if(phase==0&&tick>50&&b(s,"driving")&&b(s,"previewReady")){
    health=n(s,"health");age=n(s,"age");check(n(s,"scene")==0x52&&Math.abs(s.get("y").getAsDouble()-s.get("floor").getAsDouble())<2,"original Kakariko entrance has safe floor and positive health");
    check(mc.options.getCameraType()==CameraType.FIRST_PERSON,"portrait is already warm during first-person gameplay");
    job(mc,p->{ZeldaItems.equip(p,60);p.setItemSlot(EquipmentSlot.CHEST,new ItemStack(Items.DIAMOND_CHESTPLATE));p.inventoryMenu.broadcastChanges();});next();
   }else if(phase==1&&e>30&&mc.player.getItemBySlot(EquipmentSlot.CHEST).is(Items.DIAMOND_CHESTPLATE)){
    check(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(60)),"local player equips original Master Sword for the preview");inventory();next();
   }else if(phase==2&&n(s,"pause")==6){
    if(n(s,"page")!=3){if(e%25==0)command("ui 4096");}
    else if(n(s,"draws")>3){
     faces=n(s,"faces");draws=n(s,"draws");check(faces>200&&n(s,"vertices")>600&&n(s,"textures")>0,"real Minecraft skin, held items and armor reach independent native portrait mesh");
     check(b(s,"hidden")&&b(s,"previewReady"),"J inventory equipment page actually draws Minecraft character in Steve mode");
     check(SkyClient.sky().menuOpen(),"native pause state reaches Minecraft without opening an unrelated screen");
     report("READY_ARMORED age="+age+" "+s);next();
    }
   }else if(phase==3&&advance()){
    mc.player.setItemSlot(EquipmentSlot.CHEST,ItemStack.EMPTY);job(mc,p->{p.setItemSlot(EquipmentSlot.CHEST,ItemStack.EMPTY);p.getInventory().setChanged();p.inventoryMenu.broadcastChanges();});next();
   }else if(phase==4&&e>30&&n(s,"faces")<faces){
    check(n(s,"draws")>draws,"portrait continues drawing across native paused/interpolated frames");
    check(n(s,"faces")<faces&&mc.player.getItemBySlot(EquipmentSlot.CHEST).isEmpty(),"removing actual Minecraft armor refreshes portrait while inventory stays open");
    report("READY_SKIN age="+age+" "+s);next();
   }else if(phase==5&&advance()){command("ui 2048");next();}
   else if(phase==6&&e>25&&n(s,"pause")==6&&n(s,"page")==2){
    check(true,"Q turns away from equipment without corrupting native inventory");command("ui 4096");next();
   }else if(phase==7&&e>25&&n(s,"page")==3&&n(s,"pause")==6){check(true,"E returns to the equipment portrait");inventory();next();}
   else if(phase==8&&n(s,"pause")==0&&b(s,"driving")&&e>20){
    check(n(s,"health")==health,"closing J inventory retains Zelda health and returns Steve control");
    mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);inventory();next();
   }else if(phase==9&&n(s,"pause")==6&&n(s,"page")==3&&e>30){
    draws=n(s,"draws");check(mc.options.getCameraType()==CameraType.THIRD_PERSON_BACK&&b(s,"previewReady"),"third-person gameplay opens the same stable inventory portrait");command("mode 0");next();
   }else if(phase==10&&e>30){
    draws=n(s,"draws");check(!b(s,"enabled")&&!b(s,"hidden"),"explicit native Link mode restores native body selection");next();
   }else if(phase==11&&e>25){
    check(n(s,"draws")==draws,"native mode bypasses Minecraft portrait and falls back to original Link preview");
    report("READY_NATIVE age="+age+" "+s);next();
   }else if(phase==12&&advance()){command("mode 1");next();}
   else if(phase==13&&e>25&&n(s,"draws")>draws){check(b(s,"hidden"),"return to Steve mode restores the portrait without a world reload");inventory();next();}
   else if(phase==14&&e>20&&n(s,"pause")==0&&b(s,"driving")){
    check(n(s,"health")==health&&n(s,"age")==age,"inventory round trips preserve original save age and health");report("DONE actual inventory skin/armor/hands/page/F8 checks age="+age);done=true;
   }
  }catch(Throwable x){done=true;report("FAIL "+x);x.printStackTrace();}
 });}
}
