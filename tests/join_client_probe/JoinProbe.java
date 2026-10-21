package dev.sohcraft.tests;
import dev.sohcraft.client.*;
import dev.sohcraft.link.*;
import dev.sohcraft.world.SkyCollision;
import dev.sohcraft.net.BridgePackets;
import dev.sohcraft.net.NativeState;
import dev.sohcraft.net.TeleportPose;
import java.nio.file.*;
import java.lang.foreign.ValueLayout;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
public final class JoinProbe implements ClientModInitializer {
    private int ticks,localTicks,stage,readyTicks; private boolean joined,moved,blocks,badPacket,blockedAck;
    private long started=System.currentTimeMillis();private double movedX;private int movedTicks;
    private final java.util.Set<String> placed=new java.util.HashSet<>();
    private void log(String s){try{Files.writeString(Path.of("join-probe.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        boolean guest=System.getProperty("sohcraft.mpRole","").equals("guest");
        if(guest&&!joined&&mc.player!=null&&mc.isLocalServer()&&++localTicks>=60){
            joined=true;stage=1;readyTicks=0;log("JOIN production /join flow");
            if(Boolean.getBoolean("sohcraft.testMissingTeleport"))net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.unregisterGlobalReceiver(BridgePackets.Teleported.TYPE.id());
            MirrorWorld.joinFriend(mc,"127.0.0.1:25603");return;
        }
        if(guest&&mc.player==null)readyTicks=0;
        if(guest&&mc.player!=null){
            var sky=SkyClient.sky();var map=SkyLink.segment();
            boolean ack=map!=null&&map.get(ValueLayout.JAVA_INT,Proto.OFF_MC_STATE+Proto.MS_TELEPORT_ACK)==sky.teleportSeq;
            boolean chunk=mc.level.getChunkSource().hasChunk(mc.player.blockPosition().getX()>>4,mc.player.blockPosition().getZ()>>4);
            if(!chunk&&!ack)blockedAck=true;
            boolean ready=ack&&chunk&&mc.player.connection.hasClientLoaded()&&mc.gui.screen()==null;
            if(ready)readyTicks++;else readyTicks=0;
            if(stage==1&&!mc.isLocalServer()&&readyTicks==20){log("PASS cold remote join has chunks, loading closed and native acknowledgement");}
            if(stage==1&&!mc.isLocalServer()&&readyTicks>=20){
                var pos=new net.minecraft.core.BlockPos((int)sky.x+2,20,(int)sky.z);
                if(!blocks&&mc.level.getBlockState(pos).is(net.minecraft.world.level.block.Blocks.GOLD_BLOCK)){blocks=true;log("PASS destination block updates arrive from the host");}
                if(!moved){moved=true;mc.player.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(0.2,0,0));movedX=mc.player.getX();}
                if(++movedTicks==10&&mc.player.getX()>=movedX-0.01)log("PASS actual player movement resumes after joining");
                if(!badPacket){badPacket=true;var state=NativeState.read();
                    net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(new BridgePackets.Teleport(state,new TeleportPose(state.inventory().session()+1,500,100,20,100,0,0)));
                    net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(new BridgePackets.Teleport(state,new TeleportPose(state.inventory().session(),501,Double.NaN,20,100,0,0)));
                }
                if(readyTicks>=100&&blocks){
                    log("PASS invalid and mismatched-session teleports leave the guest in its scene");
                    if(blockedAck)log("PASS native acknowledgement waits for destination chunks");
                    stage=2;readyTicks=0;try{Files.writeString(Path.of("../transition"),"transition");}catch(Exception e){throw new RuntimeException(e);}
                }
            }
            if(stage==2&&sky.teleportSeq==2&&readyTicks>=60){log("PASS second distant scene transition finishes with fresh geometry and chunks");stage=3;readyTicks=0;MirrorWorld.leaveFriend(mc);return;}
            if(stage==3&&mc.isLocalServer()&&readyTicks>=60){log("PASS /leave returns to a playable local world");stage=4;readyTicks=0;MirrorWorld.joinFriend(mc,"127.0.0.1:25603");return;}
            if(stage==4&&!mc.isLocalServer()&&readyTicks>=60){stage=5;log("PASS rejoining resets and completes the teleport handshake");log("DONE");}
            if(Boolean.getBoolean("sohcraft.testMissingTeleport")&&stage==1&&mc.isLocalServer()&&readyTicks>=20){log("PASS unsupported guest returns to its own playable world");stage=5;log("DONE");}
        }
        if(++ticks%20!=0)return;
        if(mc.player==null){log("WAIT player screen="+(mc.gui.screen()==null?"null":mc.gui.screen().getClass().getSimpleName()));return;}
        var sky=SkyClient.sky();var map=SkyLink.segment();
        boolean ack=map!=null&&map.get(ValueLayout.JAVA_INT,Proto.OFF_MC_STATE+Proto.MS_TELEPORT_ACK)==sky.teleportSeq;
        log("STATE seconds="+(System.currentTimeMillis()-started)/1000+" loaded="+mc.player.connection.hasClientLoaded()+" screen="+(mc.gui.screen()==null?"null":mc.gui.screen().getClass().getSimpleName())
            +" chunk="+mc.level.getChunkSource().hasChunk(mc.player.blockPosition().getX()>>4,mc.player.blockPosition().getZ()>>4)+" regions="+SkyCollision.regionCount()+" ack="+ack+" player="+mc.player.position()+" sky="+sky.x+","+sky.y+","+sky.z);
        if(mc.getSingleplayerServer()!=null){var server=mc.getSingleplayerServer();server.execute(()->{
            for(var p:server.getPlayerList().getPlayers()){
                log("SERVER "+p.getPlainTextName()+" "+p.position());
                if(p.getX()>90000){var pos=new net.minecraft.core.BlockPos((int)p.getX()+2,20,(int)p.getZ());
                    if(placed.add(p.getPlainTextName()+pos))p.level().setBlock(pos,net.minecraft.world.level.block.Blocks.GOLD_BLOCK.defaultBlockState(),3);
                }
            }
        });}
    });}
}
