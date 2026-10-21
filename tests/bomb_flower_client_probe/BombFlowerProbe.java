package dev.sohcraft.tests;

import com.google.gson.*;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.item.ItemStack;

/** Actual native flower pickup/release and integrated Minecraft controls; private fixture only. */
public final class BombFlowerProbe implements ClientModInitializer {
    private int tick,phase,since,ammo,chuAmmo;private double x,z;private boolean done,releasedBomb;private static boolean fixedCamera;
    private CompletableFuture<Void> pending;
    private static void report(String s){try{Files.writeString(Path.of("bomb-flower-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    private static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
    private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
    private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
    private static int n(JsonObject s,String k){return s.get(k).getAsInt();}
    private static void right(boolean down)throws Exception{Files.writeString(Path.of("../game/right.key"),down?"1":"0");}
    private void next(){phase++;since=tick;report("PHASE "+phase);}
    private void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> task){
        var uuid=mc.player.getUUID();pending=new CompletableFuture<>();
        mc.getSingleplayerServer().execute(()->{try{task.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
    }
    private static void pickup(){SkyLink.pushEvent(Proto.EV_NATIVE_INTERACT,0,0,0,0,0,0);}
    private static void steve(Minecraft mc,JsonObject s){check(b(s,"driving")&&!SkyClient.sky().nativePlayer()&&SkyClient.sky().nativeCamera()==fixedCamera,"Steve retains movement and original camera policy phase "+n(s,"frame"));}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
        try {
            if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
            var inventory=InventorySnapshot.read();if(inventory==null||SkyClient.sky().loading())return;
            var file=Path.of("../game/flower-state.json");if(!Files.exists(file))return;
            JsonObject s;try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
            ++tick;
            if(tick-since>350)throw new IllegalStateException("Timeout phase "+phase+" native="+s);
            if(n(s,"health")<=0||Math.abs(d(s,"playerY")-d(s,"floor"))>100)throw new IllegalStateException("Unsafe native health/floor: "+s);
            // Native entry title cards consume early A presses. Retry only while
            // no pickup animation or held actor has started, never while carrying.
            if((phase==3||phase==9)&&!b(s,"held")&&(n(s,"playerFlags")&(1<<11))==0&&tick-since>25&&(tick-since)%20==0)pickup();
            if(phase==0&&tick>40){
                check(Math.abs(d(s,"playerY")-d(s,"floor"))<2,"original Market entrance starts on a verified native floor");
                ammo=n(s,"ammo");chuAmmo=n(s,"chuAmmo");
                fixedCamera=SkyClient.sky().nativeCamera();
                mc.player.getInventory().setSelectedSlot(0);
                job(mc,p->{p.getInventory().setSelectedSlot(0);ZeldaItems.equip(p,60);});next();
            } else if(phase==1&&n(s,"selected")==60&&mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(60))){
                check(!mc.player.getOffhandItem().isEmpty(),"Zelda sword and offhand shield present before flower pickup");
                Files.writeString(Path.of("../game/flower-command.txt"),"flower");next();
            } else if(phase==2&&b(s,"root")&&tick-since>12){pickup();next();}
            else if(phase==3&&b(s,"held")&&n(s,"heldId")==0x4c&&tick-since>24){
                check(n(s,"params")==0&&b(s,"parent"),"G picks original rooted Bomb Flower into original native bomb body");
                check(b(s,"rootStable"),"rooted plant remains at its original position");
                check(Math.abs(d(s,"y")-d(s,"playerY")-d(s,"eye")*40-12)<1,"picked flower follows Steve's head height");
                steve(mc,s);check(n(s,"ammo")==ammo,"flower pickup spends no bomb inventory ammo");
                right(true);next();
            } else if(phase==4&&b(s,"body")&&!b(s,"parent")&&!b(s,"held")){
                check(d(s,"speed")>=7&&d(s,"vy")>0,"right-click throws picked flower while stationary with another Zelda item selected");
                check(n(s,"ammo")==ammo,"throwing flower spends no bomb ammo");steve(mc,s);
                x=d(s,"x");z=d(s,"z");right(false);next();
            } else if(phase==5&&Math.hypot(d(s,"x")-x,d(s,"z")-z)>32){check(true,"thrown flower travels through the original native physics path");next();}
            else if(phase==6&&n(s,"params")==1){check(true,"original Bomb Flower fuse reaches native explosion");next();}
            else if(phase==7&&b(s,"root")&&d(s,"rootScale")>=1&&b(s,"driving")){
                check(b(s,"rootStable"),"original Bomb Flower plant regrows and offers another pickup");
                mc.player.getInventory().setSelectedSlot(8);
                job(mc,p->{
                    var inv=p.getInventory();var old=inv.getItem(8);
                    // Preserve the mirrored loadout; deleting a Zelda stack would
                    // cause the normal sync to recreate it in this empty slot.
                    if(!old.isEmpty()){
                        int free=-1;for(int i=9;i<36;i++)if(inv.getItem(i).isEmpty()){free=i;break;}
                        if(free<0)throw new IllegalStateException("Fixture has no free inventory slot");
                        inv.setItem(free,old);inv.setItem(8,ItemStack.EMPTY);
                    }
                    inv.setSelectedSlot(8);inv.setChanged();p.inventoryMenu.broadcastFullState();
                });next();
            } else if(phase==8&&n(s,"selected")==255&&tick-since>8){
                // A server-side slot change does not select the client's hotbar.
                mc.player.getInventory().setSelectedSlot(8);
                if(!mc.player.getMainHandItem().isEmpty())return;
                pickup();next();
            }
            else if(phase==9&&b(s,"held")&&n(s,"heldId")==0x4c&&tick-since>24){
                mc.options.keyShift.setDown(true);next();
            } else if(phase==10&&(n(s,"flags")&Proto.MC_SNEAKING)!=0&&tick-since>5){right(true);next();}
            else if(phase==11&&b(s,"body")&&!b(s,"parent")&&!b(s,"held")){
                check(d(s,"speed")==0&&Math.abs(d(s,"y")-d(s,"playerY"))<4,"crouch plus right-click places flower at Steve's feet with an empty hand");
                check(n(s,"ammo")==ammo,"placing flower spends no bomb ammo");steve(mc,s);right(false);mc.options.keyShift.setDown(false);next();
            } else if(phase==12&&n(s,"params")==1){check(true,"placed flower retains original native fuse and explosion");next();}
            else if(phase==13&&b(s,"driving")&&tick-since>35){job(mc,p->ZeldaItems.equip(p,2));next();}
            else if(phase==14&&n(s,"selected")==2&&mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(2))){right(true);mc.options.keyUse.setDown(true);next();}
            else if(phase==15&&b(s,"held")&&n(s,"heldId")==0x10&&tick-since>16){
                check(n(s,"ammo")==ammo-1,"holding the inventory bomb's first click creates exactly one bomb and does not auto-throw");
                steve(mc,s);right(false);mc.options.keyUse.setDown(false);next();
            } else if(phase==16&&tick-since>6){check(b(s,"held"),"releasing the first bomb press keeps it carried");right(true);next();}
            else if(phase==17&&!releasedBomb&&b(s,"body")&&!b(s,"parent")&&!b(s,"held")){
                check(d(s,"speed")>=7&&d(s,"vy")>0&&n(s,"ammo")==ammo-1,"second inventory-bomb click throws without spending another bomb");
                releasedBomb=true;since=tick;
            } else if(phase==17&&releasedBomb&&tick-since>16){
                check(!b(s,"held")&&n(s,"ammo")==ammo-1,"holding the throw click after release never draws an extra inventory bomb");
                right(false);job(mc,p->ZeldaItems.equip(p,9));next();
            } else if(phase==18&&n(s,"selected")==9&&tick-since>25){right(true);mc.options.keyUse.setDown(true);next();}
            else if(phase==19&&b(s,"held")&&n(s,"heldId")==0xda&&tick-since>16){
                check(n(s,"chuAmmo")==chuAmmo-1,"holding the Bombchu first click creates exactly one carried Bombchu");
                right(false);mc.options.keyUse.setDown(false);next();
            } else if(phase==20&&tick-since>6){check(b(s,"held"),"first Bombchu release keeps it carried");right(true);next();}
            else if(phase==21&&b(s,"body")&&!b(s,"parent")&&!b(s,"held")&&d(s,"speed")>=7){
                check(n(s,"chuAmmo")==chuAmmo-1,"second Bombchu click deploys native surface movement without extra ammo");
                right(false);steve(mc,s);done=true;report("DONE actual native Bomb Flower / Minecraft controls");mc.stop();
            }
        }catch(Throwable e){done=true;try{right(false);}catch(Exception ignored){}mc.options.keyUse.setDown(false);mc.options.keyShift.setDown(false);report("FAIL "+e);e.printStackTrace();}
    });}
}
