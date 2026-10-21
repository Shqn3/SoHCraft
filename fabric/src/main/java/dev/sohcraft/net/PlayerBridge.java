package dev.sohcraft.net;

import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import dev.sohcraft.combat.HealthExchange;
import java.util.*;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.player.Player;

/** Server-thread state, separately owned by each connection. Stale guest data cannot operate on the host. */
public final class PlayerBridge {
    @FunctionalInterface public interface SurfaceReporter {
        void report(dev.sohcraft.item.ZeldaArrow arrow,Player player,net.minecraft.world.phys.Vec3 point,boolean hookable);
    }
    public static SurfaceReporter surfaceReporter;
    public static void reportSurface(dev.sohcraft.item.ZeldaArrow arrow,Player player,net.minecraft.world.phys.Vec3 point,boolean hookable){
        if(surfaceReporter!=null)surfaceReporter.report(arrow,player,point,hookable);
    }
    public static final class Guest {
        public NativeState state;
        public int tick=-1;
        public final ZeldaAmmo ammo=new ZeldaAmmo();
        public final HealthExchange health=new HealthExchange();
        public int teleportSession,teleportSequence;
    }
    private static final Map<UUID,Guest> guests=new HashMap<>();
    public static Guest guest(ServerPlayer p) {
        var g=guests.get(p.getUUID());
        return g!=null && p.level().getServer().getTickCount()-g.tick<=60 ? g : null;
    }
    public static void accept(ServerPlayer p,NativeState state) {
        if(SkyNet.isHost(p)||!p.level().getServer().getWorldData().getLevelName().equals(dev.sohcraft.SoHCraft.WORLD_NAME)||!state.valid())return;
        var g=guests.computeIfAbsent(p.getUUID(),id->new Guest());
        int now=p.level().getServer().getTickCount();
        if(now==g.tick)return;
        g.state=state;g.tick=now;
    }
    /** Vanilla teleport updates the server's chunk subscriptions and movement acknowledgement. */
    public static void teleport(ServerPlayer p,BridgePackets.Teleport request) {
        var pose=request.pose();var state=request.state();
        if(SkyNet.isHost(p)||!p.level().getServer().getWorldData().getLevelName().equals(dev.sohcraft.SoHCraft.WORLD_NAME)
            ||!pose.valid()||!state.valid()||state.sky().loading()||pose.session()!=state.inventory().session()
            ||!ServerPlayNetworking.canSend(p,BridgePackets.Teleported.TYPE))return;
        accept(p,state);var g=guest(p);if(g==null)return;
        if(g.teleportSession!=pose.session()||g.teleportSequence!=pose.sequence()) {
            g.teleportSession=pose.session();g.teleportSequence=pose.sequence();
            p.teleportTo(pose.x(),pose.y(),pose.z());p.setYRot(pose.yaw());p.setXRot(pose.pitch());p.resetFallDistance();
            dev.sohcraft.SoHCraft.LOG.info("SoHCraft: guest scene teleport acknowledged for {} (sequence {})",p.getPlainTextName(),pose.sequence());
        }
        ServerPlayNetworking.send(p,new BridgePackets.Teleported(pose.session(),pose.sequence()));
    }
    public static void remove(UUID id){guests.remove(id);dev.sohcraft.combat.SkyCombat.removePlayer(id);}
    public static void clear(){guests.clear();dev.sohcraft.combat.SkyCombat.clear();dev.sohcraft.combat.SharedHealth.reset();dev.sohcraft.combat.SpinAttack.reset();}
    public static InventorySnapshot inventory(Player p) {
        if(p instanceof ServerPlayer sp&&!SkyNet.isHost(sp)){var g=guest(sp);return g==null?null:g.state.inventory();}
        return p instanceof ServerPlayer || p.isLocalPlayer()?InventorySnapshot.read():null;
    }
    public static SkyLink.SkyState sky(Player p) {
        if(p instanceof ServerPlayer sp&&!SkyNet.isHost(sp)){var g=guest(sp);return g==null?null:g.state.sky();}
        if(!(p instanceof ServerPlayer)&&!p.isLocalPlayer())return null;
        var sky=new SkyLink.SkyState();return SkyLink.readSkyState(sky)?sky:null;
    }
    public static void event(Player p,int kind,int id,float a,float b,float c,float d,int flags,int extra) {
        if(!(p instanceof ServerPlayer sp))return;
        if(SkyNet.isHost(sp)){SkyLink.pushEvent(kind,id,a,b,c,d,flags,extra);return;}
        var g=guest(sp);if(g==null||!ServerPlayNetworking.canSend(sp,BridgePackets.Event.TYPE))return;
        var event=new BridgePackets.Event(g.state.inventory().session(),kind,id,a,b,c,d,flags,extra);
        if(event.allowed())ServerPlayNetworking.send(sp,event);
    }
    public static void event(Player p,int kind,int id,float a,float b,float c,float d,int flags){event(p,kind,id,a,b,c,d,flags,0);}
}
