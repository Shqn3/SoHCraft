package dev.sohcraft.net;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.combat.HealthExchange;
import dev.sohcraft.link.Proto;
import net.fabricmc.fabric.api.networking.v1.*;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerLifecycleEvents;
import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import net.minecraft.resources.Identifier;

/** Payload identities come from the authenticated connection, never a player ID in the packet. */
public final class BridgePackets {
    private static <T extends CustomPacketPayload> CustomPacketPayload.Type<T> type(String name) {
        return new CustomPacketPayload.Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,name));
    }
    public record State(NativeState state) implements CustomPacketPayload {
        public static final Type<State> TYPE=BridgePackets.type("native_state");
        public static final StreamCodec<RegistryFriendlyByteBuf,State> CODEC=StreamCodec.of((b,p)->p.state.write(b),b->new State(NativeState.read(b)));
        public Type<State> type(){return TYPE;}
    }
    public record Teleport(NativeState state,TeleportPose pose) implements CustomPacketPayload {
        public static final Type<Teleport> TYPE=BridgePackets.type("native_teleport");
        public static final StreamCodec<RegistryFriendlyByteBuf,Teleport> CODEC=StreamCodec.of((b,p)->{
            p.state.write(b);b.writeInt(p.pose.session());b.writeInt(p.pose.sequence());
            b.writeDouble(p.pose.x());b.writeDouble(p.pose.y());b.writeDouble(p.pose.z());b.writeFloat(p.pose.yaw());b.writeFloat(p.pose.pitch());
        },b->new Teleport(NativeState.read(b),new TeleportPose(b.readInt(),b.readInt(),b.readDouble(),b.readDouble(),b.readDouble(),b.readFloat(),b.readFloat())));
        public Type<Teleport> type(){return TYPE;}
    }
    public record Teleported(int session,int sequence) implements CustomPacketPayload {
        public static final Type<Teleported> TYPE=BridgePackets.type("native_teleported");
        public static final StreamCodec<RegistryFriendlyByteBuf,Teleported> CODEC=StreamCodec.of((b,p)->{b.writeInt(p.session);b.writeInt(p.sequence);},b->new Teleported(b.readInt(),b.readInt()));
        public Type<Teleported> type(){return TYPE;}
    }
    public record Event(int session,int kind,int id,float a,float b,float c,float d,int flags,int extra) implements CustomPacketPayload {
        public static final Type<Event> TYPE=BridgePackets.type("native_event");
        public static final StreamCodec<RegistryFriendlyByteBuf,Event> CODEC=StreamCodec.of((b,p)->{
            b.writeInt(p.session);b.writeInt(p.kind);b.writeInt(p.id);b.writeFloat(p.a);b.writeFloat(p.b);b.writeFloat(p.c);b.writeFloat(p.d);b.writeInt(p.flags);b.writeInt(p.extra);
        },b->new Event(b.readInt(),b.readInt(),b.readInt(),b.readFloat(),b.readFloat(),b.readFloat(),b.readFloat(),b.readInt(),b.readInt()));
        public Type<Event> type(){return TYPE;}
        public boolean allowed(){return switch(kind){
            case Proto.EV_SPIN_CHARGE,Proto.EV_ZELDA_ITEM,Proto.EV_ZELDA_CONSUME,Proto.EV_ZELDA_SPIN,Proto.EV_ZELDA_IMPACT,
                 Proto.EV_HIT_ACTOR,Proto.EV_ARROW_STUCK,Proto.EV_EXPLOSION -> true;
            default -> false;
        };}
    }
    public record Health(HealthExchange.Snapshot state) implements CustomPacketPayload {
        public static final Type<Health> TYPE=BridgePackets.type("native_health");
        public static final StreamCodec<RegistryFriendlyByteBuf,Health> CODEC=StreamCodec.of((b,p)->{
            b.writeInt(p.state.session());b.writeInt(p.state.revision());b.writeDouble(p.state.delta());
        },b->new Health(new HealthExchange.Snapshot(b.readInt(),b.readInt(),b.readDouble())));
        public Type<Health> type(){return TYPE;}
    }
    public record SpinResult(int token,int level) implements CustomPacketPayload {
        public static final Type<SpinResult> TYPE=BridgePackets.type("spin_result");
        public static final StreamCodec<RegistryFriendlyByteBuf,SpinResult> CODEC=StreamCodec.of((b,p)->{b.writeInt(p.token);b.writeInt(p.level);},
            b->new SpinResult(b.readInt(),b.readInt()));
        public Type<SpinResult> type(){return TYPE;}
    }
    public record Surface(int session,int entity,float x,float y,float z,boolean hookable) implements CustomPacketPayload {
        public static final Type<Surface> TYPE=BridgePackets.type("native_surface");
        public static final StreamCodec<RegistryFriendlyByteBuf,Surface> CODEC=StreamCodec.of((b,p)->{
            b.writeInt(p.session);b.writeInt(p.entity);b.writeFloat(p.x);b.writeFloat(p.y);b.writeFloat(p.z);b.writeBoolean(p.hookable);
        },b->new Surface(b.readInt(),b.readInt(),b.readFloat(),b.readFloat(),b.readFloat(),b.readBoolean()));
        public Type<Surface> type(){return TYPE;}
    }
    public static void init(){
        OnlineRelay.init();
        PayloadTypeRegistry.serverboundPlay().register(Teleport.TYPE,Teleport.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Teleported.TYPE,Teleported.CODEC);
        ServerPlayNetworking.registerGlobalReceiver(Teleport.TYPE,(p,c)->c.server().execute(()->PlayerBridge.teleport(c.player(),p)));
        ServerPlayConnectionEvents.JOIN.register((handler,sender,server)->{
            var player=handler.getPlayer();
            if(server.getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME)&&!SkyNet.isHost(player)
                &&!ServerPlayNetworking.canSend(player,Teleported.TYPE))
                player.connection.disconnect(net.minecraft.network.chat.Component.literal("Scene loading requires SoHCraft 0.2.19 on both PCs. Update the guest's native game and Fabric mod."));
        });
        PayloadTypeRegistry.serverboundPlay().register(Surface.TYPE,Surface.CODEC);
        ServerPlayNetworking.registerGlobalReceiver(Surface.TYPE,(p,c)->c.server().execute(()->{
            var guest=PlayerBridge.guest(c.player());
            if(guest==null||guest.state.inventory().session()!=p.session||!Float.isFinite(p.x)||!Float.isFinite(p.y)||!Float.isFinite(p.z))return;
            var entity=c.player().level().getEntity(p.entity);
            if(entity instanceof dev.sohcraft.item.ZeldaArrow arrow && arrow.getOwner()==c.player()
                && arrow.position().distanceToSqr(new net.minecraft.world.phys.Vec3(p.x,p.y,p.z))<=64)
                arrow.nativeSurface(new net.minecraft.world.phys.Vec3(p.x,p.y,p.z),p.hookable);
        }));
        PayloadTypeRegistry.serverboundPlay().register(State.TYPE,State.CODEC);
        PayloadTypeRegistry.serverboundPlay().register(SpinResult.TYPE,SpinResult.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Event.TYPE,Event.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Health.TYPE,Health.CODEC);
        ServerPlayNetworking.registerGlobalReceiver(State.TYPE,(p,c)->c.server().execute(()->PlayerBridge.accept(c.player(),p.state)));
        ServerPlayNetworking.registerGlobalReceiver(SpinResult.TYPE,(p,c)->c.server().execute(()->dev.sohcraft.combat.SpinAttack.complete(c.player(),p.token,p.level)));
        ServerPlayConnectionEvents.DISCONNECT.register((handler,server)->PlayerBridge.remove(handler.getPlayer().getUUID()));
        ServerLifecycleEvents.SERVER_STOPPED.register(server->PlayerBridge.clear());
    }
}
