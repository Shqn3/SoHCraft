package dev.sohcraft.tests;
import dev.sohcraft.item.*;
import dev.sohcraft.client.SkyClient;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.phys.Vec3;
import java.nio.file.*;
public final class HookWaterProbe implements ClientModInitializer {
    private int tick,finishedTicks; private boolean started,pulled,returned,checkedMotion;
    private final boolean water=Boolean.getBoolean("sohcraft.testWater");
    private static void check(boolean ok,String message){try{Files.writeString(Path.of("hook-water-client.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked()||SkyClient.sky().loading()||InventorySnapshot.read()==null)return;
        var sky=SkyClient.sky();var uuid=mc.player.getUUID();var server=mc.getSingleplayerServer();
        if(!started){started=true;server.execute(()->{var sp=server.getPlayerList().getPlayer(uuid);if(sp!=null)ZeldaItems.equip(sp,11);});}
        ++tick;
        if(tick>80&&tick<=110&&!pulled){
            double x=(sky.worldId%64)*2048.0+(water?-179:-1533)/40.0;
            double y=(water?90:567)/40.0;
            double z=(sky.worldId/64)*2048.0+(water?-1300:-180)/40.0;
            mc.player.setPos(x,y,z);mc.player.setDeltaMovement(Vec3.ZERO);
            mc.player.getAbilities().mayfly=true;mc.player.getAbilities().flying=true;
            boolean initial=tick==81;
            server.execute(()->{var sp=server.getPlayerList().getPlayer(uuid);if(sp!=null){if(initial)sp.teleportTo(x,y,z);else sp.setPos(x,y,z);sp.setDeltaMovement(Vec3.ZERO);sp.connection.resetPosition();sp.getAbilities().mayfly=true;sp.getAbilities().flying=true;}});
            double aim=Math.toDegrees(Math.atan2(mc.player.getEyeY()*40-(water?135:631.8),water?200:150));
            try{Files.writeString(Path.of("../aim.txt"),(water?"0 ":"-90 ")+aim);}catch(Exception e){throw new RuntimeException(e);}
        }
        if(tick==100){check(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(11)),"real Minecraft equips longshot");mc.options.keyUse.setDown(true);}
        if(tick==105)mc.options.keyUse.setDown(false);
        if(sky.hookshotMovement()){
            pulled=true;
            mc.player.getAbilities().flying=false;
            server.execute(()->{var sp=server.getPlayerList().getPlayer(uuid);if(sp!=null)sp.getAbilities().flying=false;});
            if(!checkedMotion){checkedMotion=true;check(sky.nativePlayer()&&!sky.nativeCamera(),"native grapple owns position while Steve keeps camera");check(mc.player.noPhysics,"native grapple suppresses local Minecraft collision");}
        }
        if(pulled&&!sky.nativePlayer()&&!returned){returned=true;check(!mc.player.noPhysics,"ordinary Minecraft collision restores after grapple recovery");check(!mc.player.isUsingItem(),"right-click release leaves no stuck item use");}
        if(returned&&++finishedTicks==20){
            var pose=mc.player.position();server.execute(()->{var sp=server.getPlayerList().getPlayer(uuid);if(sp!=null)check(sp.position().distanceTo(pose)<0.3,"integrated server agrees with returned Steve position");});
            check(true,"DONE real Minecraft "+(water?"underwater":"platform")+" hookshot");
        }
        if(tick==400&&!returned)check(false,"grapple/recovery did not finish: pulled="+pulled+" sky="+sky.flags);
    });}
}
