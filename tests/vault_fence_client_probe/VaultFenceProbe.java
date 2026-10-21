package dev.sohcraft.tests;

import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.core.BlockPos;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.level.block.Blocks;

/** Actual Kakariko fence-top vaults through native Space polling and real Minecraft. */
public final class VaultFenceProbe implements ClientModInitializer {
    private int tick,phase,since,which,samples,health;private boolean done;private double startY,maxY;
    private CompletableFuture<Void> pending;private final List<BlockPos> roof=new ArrayList<>();
    private static void report(String s){try{Files.writeString(Path.of("vault-fence-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    private static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
    private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
    private static int n(JsonObject s,String k){return s.get(k).getAsInt();}
    private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
    private static void key(boolean down)throws Exception{Files.writeString(Path.of("../game/vault-key.txt"),down?"1":"0");}
    private static void command(String s)throws Exception{Files.writeString(Path.of("../game/vault-command.txt"),s);}
    private void next(){phase++;since=tick;report("PHASE "+which+":"+phase);}
    private String label(){return which==0?"ten-unit fence":"twenty-unit fence";}
    private void position()throws Exception{command(which==0?"position 1035 260 600 90":"position 850 200 75 0");}
    private void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> work){
        var uuid=mc.player.getUUID();pending=new CompletableFuture<>();
        mc.getSingleplayerServer().execute(()->{try{work.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
    }
    private static void walk(Minecraft mc,double dx,double dz){
        double a=Math.toRadians(mc.player.getYRot()),f=-Math.sin(a)*dx+Math.cos(a)*dz,l=Math.cos(a)*dx+Math.sin(a)*dz;
        mc.options.keyUp.setDown(f>.4);mc.options.keyDown.setDown(f<-.4);mc.options.keyLeft.setDown(l>.4);mc.options.keyRight.setDown(l<-.4);
    }
    private void toward(Minecraft mc){walk(mc,which==0?-1:0,which==0?0:1);}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
        try{
            if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
            var f=Path.of("../game/vault-state.json");if(!Files.exists(f))return;
            JsonObject s;try{s=JsonParser.parseString(Files.readString(f)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
            ++tick;if(tick%20==0)report("STATE "+which+":"+phase+" "+s+" client="+mc.player.position());
            if(tick-since>400)throw new IllegalStateException("Timeout "+which+":"+phase+" "+s);
            if(SkyClient.sky().loading())return;
            if(n(s,"health")<=0||(b(s,"driving")&&!b(s,"vault")&&d(s,"y")<d(s,"floor")-30))throw new IllegalStateException("Unsafe native floor/health "+s);
            if(phase==0&&tick>40&&b(s,"driving")){
                check(n(s,"scene")==0x52&&Math.abs(d(s,"y")-d(s,"floor"))<2,"original Kakariko entrance has a safe native floor");
                int w=SkyClient.sky().worldId;
                int rx=(int)Math.floor(1005/40.0+(w%64)*2048),rz=(int)Math.floor(600/40.0+(w/64)*2048);
                // Remove only this fixture's prior ceiling in its private world.
                job(mc,p->{for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++)p.level().setBlock(new BlockPos(rx+dx,9,rz+dz),Blocks.AIR.defaultBlockState(),3);});
                health=n(s,"health");position();next();
            }else if(phase==1&&b(s,"driving")&&tick-since>25){toward(mc);next();}
            else if(phase==2){toward(mc);if(tick-since>18){walk(mc,0,0);next();}}
            else if(phase==3&&tick-since>12){
                check(n(s,"ledge")>=2&&Math.abs(d(s,"rise")-60)<2&&d(s,"reach")==111,label()+" is inside adult Link's original native ledge reach");
                check(!b(s,"oldLanding"),"previous full-footprint landing rejects the actual "+label());
                if(which==0){key(true);next();}else{mc.options.keyShift.setDown(true);phase=6;since=tick;}
            }else if(phase==4&&tick-since>14){
                check(!b(s,"vault"),"Space without crouching does not start a fence vault");
                key(false);mc.options.keyShift.setDown(true);
                int w=SkyClient.sky().worldId;
                int x=(int)Math.floor(1005/40.0+(w%64)*2048),z=(int)Math.floor(600/40.0+(w/64)*2048);
                for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++)roof.add(new BlockPos(x+dx,9,z+dz));
                job(mc,p->{for(var pos:roof){if(!p.level().getBlockState(pos).isAir())throw new IllegalStateException("Roof fixture requires air");p.level().setBlock(pos,Blocks.STONE.defaultBlockState(),3);}});next();
            }else if(phase==5&&tick-since>35&&(n(s,"flags")&Proto.MC_SNEAKING)!=0&&b(s,"nativeEligible")&&!b(s,"landing")){
                key(true);next();
            }else if(phase==6){
                if(which==0&&tick-since>14){
                    // A rejected vault retains the normal Minecraft jump.
                    check(!b(s,"vault"),"real placed-block ceiling rejects the fence vault");key(false);
                    job(mc,p->{for(var pos:roof)p.level().setBlock(pos,Blocks.AIR.defaultBlockState(),3);});next();
                }else if(which==1&&tick-since>15&&b(s,"nativeEligible")&&b(s,"landing")){startY=d(s,"y");key(true);phase=8;since=tick;}
            }else if(phase==7&&tick-since>35&&b(s,"landing")&&b(s,"nativeEligible")){
                check(true,"removing the actual ceiling restores a clear narrow landing");startY=d(s,"y");key(true);next();
            }else if(phase==8&&b(s,"vault")){
                check(true,"crouch plus Space starts vault on the actual "+label());
                samples=0;maxY=startY;key(false);next();
            }else if(phase==9){
                if(b(s,"vault")){
                    samples++;maxY=Math.max(maxY,d(s,"y"));
                    if(!b(s,"hidden")||SkyClient.sky().nativeCamera())throw new IllegalStateException("Link body or native camera appeared during vault "+s);
                }else if(b(s,"driving")&&tick-since>10){
                    check(samples>=3&&maxY>startY+30,"native vault has visible intermediate motion on the "+label());
                    check(Math.abs(d(s,"y")-(which==0?320:260))<2,"Steve reaches the original "+label()+" top");
                    double a=which==0?d(s,"x"):d(s,"z");
                    check(a>(which==0?1000:104)&&a<(which==0?1010:124),"landing stays inside the actual "+label()+" strip");
                    mc.options.keyShift.setDown(false);next();
                }
            }else if(phase==10&&tick-since>20){
                check(b(s,"driving")&&!b(s,"nativePlayer")&&Math.abs(d(s,"y")-d(s,"floor"))<2,"standing Steve remains supported on the "+label());
                check(Math.hypot(Math.hypot(d(s,"x")-d(s,"mcX"),d(s,"z")-d(s,"mcZ")),d(s,"y")-d(s,"mcY"))<1,"Link stays attached after the "+label()+" vault");
                check(n(s,"health")==health,"vaulting the "+label()+" causes no damage");
                var pos=mc.player.position();job(mc,p->check(p.position().distanceTo(pos)<.15,"actual client/server agree on the "+label()+" top"));
                walk(mc,which==0?0:1,which==0?1:0);next();
            }else if(phase==11){
                walk(mc,which==0?0:1,which==0?1:0);
                if(tick-since>6){walk(mc,0,0);next();}
            }else if(phase==12&&tick-since>12){
                check(b(s,"driving")&&Math.abs(d(s,"y")-(which==0?320:260))<2,"Steve can walk along the original "+label()+" after handoff");
                if(which==0){which=1;position();phase=1;since=tick;}else{done=true;report("DONE actual Kakariko narrow-fence vaults and headroom/crouch regression");mc.stop();}
            }
        }catch(Throwable e){done=true;walk(mc,0,0);mc.options.keyShift.setDown(false);try{key(false);}catch(Exception ignored){}report("FAIL "+e);e.printStackTrace();}
    });}
}
