package dev.sohcraft.tests;

import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.world.*;
import java.nio.file.*;
import java.util.ArrayList;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.phys.*;

/** Actual client/server/native obstruction tests on a disposable private mapping. */
public final class CollisionSyncProbe implements ClientModInitializer {
    private int tick,phase,since,webId,setupSince;private double startX,startZ,wallX,webZ;private boolean done,deku,entranceChecked;
    private CompletableFuture<Void> pending;
    private static void report(String s){try{Files.writeString(Path.of("collision-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    private static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
    private static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
    private static int n(JsonObject s,String k){return s.get(k).getAsInt();}
    private static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
    private static void command(String s)throws Exception{Files.writeString(Path.of("../game/collision-command.txt"),s);}
    private void next(){phase++;since=tick;report("PHASE "+phase);}
    private void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> work){
        var uuid=mc.player.getUUID();pending=new CompletableFuture<>();
        mc.getSingleplayerServer().execute(()->{try{work.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
    }
    private static void walk(Minecraft mc,double dx,double dz){
        double a=Math.toRadians(mc.player.getYRot());
        double forward=-Math.sin(a)*dx+Math.cos(a)*dz;
        double left=Math.cos(a)*dx+Math.sin(a)*dz;
        mc.options.keyUp.setDown(forward>0.4);mc.options.keyDown.setDown(forward< -0.4);
        mc.options.keyLeft.setDown(left>0.4);mc.options.keyRight.setDown(left< -0.4);
    }
    private static void aligned(JsonObject s,String label){
        check(b(s,"driving")&&!b(s,"nativePlayer")&&!b(s,"scripted"),label+" keeps Minecraft movement ownership");
        // The native observer runs after the completed player/attachment update.
        check(Math.sqrt(Math.pow(d(s,"x")-d(s,"mcX"),2)+Math.pow(d(s,"y")-d(s,"mcY"),2)+Math.pow(d(s,"z")-d(s,"mcZ"),2))<1,label+" keeps Link attached to Steve within one native unit");
    }
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
        try{
            if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
            var f=Path.of("../game/collision-state.json");if(!Files.exists(f))return;
            JsonObject s;try{s=JsonParser.parseString(Files.readString(f)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
            ++tick;
            if(tick%20==0)report("STATE "+phase+" "+s+" client="+mc.player.position());
            if(tick-since>450)throw new IllegalStateException("Timeout phase "+phase+" "+s);
            if(SkyClient.sky().loading())return;
            if(n(s,"health")<=0||(b(s,"driving")&&d(s,"y")<d(s,"floor")-30))throw new IllegalStateException("Unsafe native health/floor "+s);
            if(phase==0&&tick>40&&b(s,"driving")){
                if(!entranceChecked){
                    deku=n(s,"scene")==0;check(deku||n(s,"scene")==0x52,"correct original scene and safe entrance");
                    check(Math.abs(d(s,"y")-d(s,"floor"))<2,"original entrance has verified native floor");
                    entranceChecked=true;setupSince=tick;
                }
                // Walk inward before spawning the wall web. The original scene
                // exit is just behind the entrance and must remain unobstructed.
                if(deku&&tick-setupSince<20){walk(mc,0,-1);return;}
                if(deku&&tick-setupSince<34){walk(mc,0,0);return;}
                if(deku&&(n(s,"scene")!=0||Math.abs(d(s,"y")-d(s,"floor"))>2))throw new IllegalStateException("No verified dungeon floor at web setup "+s);
                command(deku?"web":"fence");next();return;
            }
            if(!deku){
                if(phase==1&&b(s,"driving")&&Math.abs(d(s,"x")-1630)<2&&tick-since>25){
                    check(Math.abs(d(s,"floor")-395)<2,"reported Kakariko fence approach has original floor at 395");
                    wallX=mc.player.getX()+(1679-d(s,"x"))/40;
                    var tris=new ArrayList<SkyTri>();SkyCollision.trianglesNear(new AABB(wallX-.01,mc.player.getY(),mc.player.getZ()-.2,wallX+.01,mc.player.getY()+2,mc.player.getZ()+.2),tris);
                    check(tris.stream().anyMatch(t->Math.abs(t.minX-wallX)<.01&&Math.abs(t.maxX-wallX)<.01),"actual behind-windmill fence triangles arrive in Minecraft");
                    check(SkyCollider.collide(mc.player,new Vec3(3,0,0)).x<1.1,"actual client collider blocks the native fence");
                    job(mc,p->check(SkyEntityCollider.collide(p,new Vec3(3,0,0)).x<1.1,"actual integrated-server collider blocks the native fence"));
                    startX=d(s,"x");walk(mc,1,0);next();
                }else if(phase==2){
                    walk(mc,1,0);
                    if(tick-since>60){walk(mc,0,0);
                        check(d(s,"x")>startX+12&&d(s,"x")<1673,"real Minecraft movement reaches the fence and cannot cross it");next();}
                }else if(phase==3&&tick-since>12){
                    aligned(s,"Kakariko fence contact");var pos=mc.player.position();
                    job(mc,p->check(p.position().distanceTo(pos)<.15,"client and server agree after fence contact"));
                    startX=d(s,"x");walk(mc,-1,0);next();
                }else if(phase==4){walk(mc,-1,0);if(tick-since>14){walk(mc,0,0);check(d(s,"x")<startX-12,"Steve can walk away from the fence without Link getting stuck");command("entry");next();}}
                else if(phase==5&&b(s,"driving")&&Math.hypot(d(s,"x")-d(s,"entryX"),d(s,"z")-d(s,"entryZ"))<3&&tick-since>25){aligned(s,"return to original Kakariko entrance");walk(mc,-1,0);next();}
                else if(phase==6){
                    if(n(s,"scene")==0x51&&b(s,"driving")){walk(mc,0,0);check(true,"Steve and Link traverse the original Kakariko-to-Hyrule Field loading zone after fence contact");next();}
                    else walk(mc,-1,0);
                }else if(phase==7&&tick-since>20){aligned(s,"Hyrule Field after original loading zone");done=true;report("DONE Kakariko fence and native loading-zone path");mc.stop();}
            }else{
                if(phase==1&&b(s,"web")&&n(s,"webId")!=0&&tick-since>20){
                    webId=n(s,"webId");var web=DynamicPlatforms.snapshot().find(webId);
                    if(web==null)return;
                    check(web.triangles().size()==4,"all four original Deku Tree wall-web triangles reach Minecraft");
                    webZ=d(s,"webZ");startZ=d(s,"z");
                    check(SkyCollider.collide(mc.player,new Vec3(0,0,6)).z<2.4,"actual client collider blocks original wall-web actor");
                    job(mc,p->check(SkyEntityCollider.collide(p,new Vec3(0,0,6)).z<2.4,"actual integrated-server collider blocks original wall-web actor"));
                    walk(mc,0,1);next();
                }else if(phase==2){walk(mc,0,1);if(tick-since>60){walk(mc,0,0);check(d(s,"z")>startZ+25&&d(s,"z")<webZ-6,"real Minecraft movement reaches the web and cannot cross it");next();}}
                else if(phase==3&&tick-since>12){
                    aligned(s,"Deku Tree wall-web contact");var pos=mc.player.position();
                    job(mc,p->check(p.position().distanceTo(pos)<.15,"client and server agree after web contact"));command("burn");next();
                }else if(phase==4&&!b(s,"web")&&tick-since>20&&DynamicPlatforms.snapshot().find(webId)==null){
                    check(b(s,"burnSwitch")&&b(s,"destroySwitch"),"original native burn sequence destroys web and removes its streamed collision");
                    check(SkyCollider.collide(mc.player,new Vec3(0,0,2)).z>1.9,"client collider opens after the original web burns");
                    job(mc,p->check(SkyEntityCollider.collide(p,new Vec3(0,0,2)).z>1.9,"integrated-server collider opens after the original web burns"));walk(mc,0,1);next();
                }else if(phase==5){walk(mc,0,1);if(d(s,"z")>webZ+25){walk(mc,0,0);check(true,"Steve actually walks through the opening after the web burns");next();}}
                else if(phase==6&&tick-since>12){aligned(s,"after burning and crossing wall web");var pos=mc.player.position();job(mc,p->check(p.position().distanceTo(pos)<.15,"client and server agree beyond the burned web"));next();}
                else if(phase==7){done=true;report("DONE original Deku Tree wall web and burn/removal path");mc.stop();}
            }
        }catch(Throwable e){done=true;walk(mc,0,0);report("FAIL "+e);e.printStackTrace();}
    });}
}
