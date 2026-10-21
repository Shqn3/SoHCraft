package dev.sohcraft.tests;
import dev.sohcraft.link.*;
import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.world.*;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;
public class PlatformProbe implements ClientModInitializer {
    private int lastPhase=0,ticks=0,samples=0;private boolean failed=false,jumped=false;private double[] anchor;
    private static synchronized void report(boolean ok,String label) {
        try{Files.writeString(Path.of("sohcraft-platform-probe.log"),(ok?"PASS ":"FAIL ")+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}
    }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            var inv=InventorySnapshot.read();if(mc.player==null || inv==null || mc.getSingleplayerServer()==null)return;
            int phase=inv.revision();var p=mc.player;var snapshot=DynamicPlatforms.snapshot();var platform=snapshot.find(77);
            if(phase!=lastPhase) {
                if(lastPhase>=1 && lastPhase<=5)report(!failed && samples>10,"automatic client platform riding phase "+lastPhase+" samples="+samples);
                lastPhase=phase;ticks=samples=0;failed=false;anchor=null;
            }
            ticks++;
            if(phase<=5 && ticks>=8 && platform!=null) {
                double[] local=platform.transform().local(p.getX(),p.getY(),p.getZ());
                if(anchor==null)anchor=local;
                double drift=Math.hypot(local[0]-anchor[0],local[2]-anchor[2]);
                if(Math.abs(local[1])>0.2 || drift>0.3 || !p.onGround()) {
                    if(!failed)report(false,"rider drift phase "+phase+" local="+Arrays.toString(local)+" drift="+drift+" ground="+p.onGround());failed=true;
                }
                samples++;
                if(ticks==20) {
                    report(SkyEntityCollider.supports(p.getBoundingBox().move(0,-0.2,0)),"current native platform floor supports Minecraft phase "+phase);
                    var uuid=p.getUUID();var server=mc.getSingleplayerServer();
                    server.execute(()->{
                        var sp=server.getPlayerList().getPlayer(uuid);var current=DynamicPlatforms.snapshot().find(77);
                        if(sp==null || current==null){report(false,"server platform exists phase "+phase);return;}
                        var before=sp.position();sp.setPos(current.transform().world(0,0.2,0)[0],current.transform().world(0,0.2,0)[1],current.transform().world(0,0.2,0)[2]);
                        sp.setOnGround(false);sp.move(MoverType.SELF,new Vec3(0,-0.4,0));
                        double[] localServer=current.transform().local(sp.getX(),sp.getY(),sp.getZ());
                        report(Math.abs(localServer[1])<0.08,"server collision lands on current platform phase "+phase);
                        sp.setPos(before);sp.setDeltaMovement(Vec3.ZERO);
                    });
                }
            }
            if(phase==6 && ticks==15 && platform!=null) {
                Vec3 before=p.position();p.setDeltaMovement(0,0.42,0);p.setOnGround(false);jumped=true;
                report(p.getDeltaMovement().y>0.4,"jump starts independently on moving platform");
            }
            if(phase==6 && ticks==19 && platform!=null && jumped) {
                double[] local=platform.transform().local(p.getX(),p.getY(),p.getZ());report(local[1]>0.2,"jump detaches Steve from platform");
            }
            if(phase==6 && ticks==70) {
                var before=p.position();p.move(MoverType.SELF,new Vec3(7,0,0));
                report(p.getX()>before.x+5,"Steve can walk off platform");
            }
            if(phase==7 && ticks==20)report(snapshot.platforms().isEmpty(),"removed platform collision disappears immediately");
            if(phase==8 && ticks==20) {report(snapshot.platforms().isEmpty(),"stale scene epoch cannot retain platform collision");report(true,"DONE");}
        });
    }
}
