package dev.sohcraft.tests;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.link.*;
import dev.sohcraft.world.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.phys.Vec3;
import java.nio.file.*;
import java.util.*;
public class NativePlatformProbe implements ClientModInitializer {
    private int ticks=0,riding=0,setupTicks=0;private boolean started=false,failed=false,done=false,pressedSwitch=false;private int id;
    private double minX=Double.POSITIVE_INFINITY,maxX=Double.NEGATIVE_INFINITY;
    private double[] anchor;private double maxDrift;private int teleport;
    private static synchronized void report(boolean ok,String label) {
        try{Files.writeString(Path.of("sohcraft-native-platform-probe.log"),(ok?"PASS ":"FAIL ")+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}
    }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(done || mc.player==null || mc.getSingleplayerServer()==null || !SkyClient.linked())return;
            var sky=new SkyLink.SkyState();if(!SkyLink.readSkyState(sky) || sky.loading() || sky.nativePlayer() || sky.menuOpen())return;
            var state=DynamicPlatforms.snapshot();if(state.platforms().isEmpty())return;
            var platform=state.find(id);double originZ=(sky.worldId/64)*2048.0;
            if(!pressedSwitch) {
                if(++ticks<80)return;
                DynamicPlatforms.Platform button=null;
                for(var candidate:state.platforms()){var pos=candidate.transform().world(0,0,0);if(Math.abs((pos[2]-originZ)*40-1264)<2)button=candidate;}
                if(button==null){report(false,"water switch found");done=true;return;}
                place(mc,button);pressedSwitch=true;report(true,"Steve stands on real water-level switch");return;
            }
            if(!started) {
                if(++setupTicks<100)return;
                for(var candidate:state.platforms()) {
                    double[] pos=candidate.transform().world(0,0,0),basis=candidate.transform().world(0,1,0);
                    if(Math.abs((pos[2]-originZ)*40-1050)<2 && Math.abs(basis[1]-pos[1]-0.1)<0.001) {platform=candidate;id=candidate.id();break;}
                }
                if(platform==null){report(false,"Deku Tree platform found");done=true;return;}
                if(platform.transform().world(0,0,0)[1]>-22.9){if(setupTicks>300){report(false,"real water level lowers before riding");done=true;}return;}
                double[] center=platform.transform().world(0,0,0);double height=Double.NEGATIVE_INFINITY;
                for(var t:platform.triangles())if(t.walkable) {double y=t.heightAt(center[0],center[2]);if(Double.isFinite(y))height=Math.max(height,y);}
                if(!Double.isFinite(height)){report(false,"native platform center has a floor");done=true;return;}
                Vec3 pose=new Vec3(center[0],height,center[2]);
                mc.player.setPos(pose);mc.player.setDeltaMovement(Vec3.ZERO);mc.player.setOnGround(true);mc.player.resetFallDistance();
                var uuid=mc.player.getUUID();mc.getSingleplayerServer().execute(()->{var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(uuid);sp.teleportTo(pose.x,pose.y,pose.z);sp.setDeltaMovement(Vec3.ZERO);sp.setOnGround(true);});
                started=true;report(true,"positioned actual Minecraft Steve on actual Deku Tree platform id="+id);return;
            }
            if(platform==null){report(false,"native platform retained");done=true;return;}
            if(++riding<20)return;
            double[] pos=platform.transform().world(0,0,0),local=platform.transform().local(mc.player.getX(),mc.player.getY(),mc.player.getZ());
            if(anchor==null){anchor=local.clone();teleport=sky.teleportSeq;report(true,"settled rider anchor="+Arrays.toString(anchor));}
            double drift=Math.hypot(local[0]-anchor[0],local[2]-anchor[2]);maxDrift=Math.max(maxDrift,drift);
            minX=Math.min(minX,pos[0]);maxX=Math.max(maxX,pos[0]);
            if(Math.abs(local[1])>0.25 || drift>0.5 || !mc.player.onGround() || sky.teleportSeq!=teleport) {
                if(!failed)report(false,"actual native platform rider position local="+Arrays.toString(local)+" drift="+drift+" ground="+mc.player.onGround()+" teleport="+sky.teleportSeq+" initial="+teleport);failed=true;
            }
            if(riding==180) {report(!failed && maxX-minX>1,"actual Minecraft Steve rides actual Deku Tree platform for 8 seconds travel="+(maxX-minX)+" maxLocalDrift="+maxDrift);report(true,"DONE");done=true;}
        });
    }
    private static void place(net.minecraft.client.Minecraft mc,DynamicPlatforms.Platform platform) {
        var center=platform.transform().world(0,0,0);double height=Double.NEGATIVE_INFINITY;
        for(var t:platform.triangles())if(t.walkable){double y=t.heightAt(center[0],center[2]);if(Double.isFinite(y))height=Math.max(height,y);}
        Vec3 pose=new Vec3(center[0],height,center[2]);mc.player.setPos(pose);mc.player.setDeltaMovement(Vec3.ZERO);mc.player.setOnGround(true);mc.player.resetFallDistance();
        var uuid=mc.player.getUUID();mc.getSingleplayerServer().execute(()->{var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(uuid);sp.teleportTo(pose.x,pose.y,pose.z);sp.setDeltaMovement(Vec3.ZERO);sp.setOnGround(true);});
    }
}
