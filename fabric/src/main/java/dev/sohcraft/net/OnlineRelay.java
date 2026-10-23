package dev.sohcraft.net;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.link.Proto;
import java.util.*;
import java.util.concurrent.ConcurrentHashMap;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerLifecycleEvents;
import net.fabricmc.fabric.api.networking.v1.*;
import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.chat.Component;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import net.minecraft.resources.Identifier;
import net.minecraft.server.level.ServerPlayer;

/**
 * Host-side ShipwrightOnline session for the mirror world. The host's SoH runs OOTServer on this PC;
 * each guest's game reaches it through TCP streams carried by the authenticated Minecraft connection.
 */
public final class OnlineRelay {
    /** Host to its own server: start or update the session; port is the local OOTServer once SoH reports it. */
    public record Host(String key,int mode,int port) implements CustomPacketPayload {
        public static final Type<Host> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"online_host"));
        public static final StreamCodec<RegistryFriendlyByteBuf,Host> CODEC=StreamCodec.of((b,p)->{b.writeUtf(p.key,36);b.writeInt(p.mode);b.writeInt(p.port);},
            b->new Host(b.readUtf(36),b.readInt(),b.readInt()));
        public Type<Host> type(){return TYPE;}
    }
    /** Server to each player: their role in the session (0 ends it). */
    public record Session(int role,String key,int mode) implements CustomPacketPayload {
        public static final Type<Session> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"online_session_033"));
        public static final StreamCodec<RegistryFriendlyByteBuf,Session> CODEC=StreamCodec.of((b,p)->{b.writeInt(p.role);b.writeUtf(p.key,36);b.writeInt(p.mode);},
            b->new Session(b.readInt(),b.readUtf(36),b.readInt()));
        public Type<Session> type(){return TYPE;}
    }
    /** One relayed TCP stream message between a guest's game and the host's OOTServer. */
    public record Stream(int id,int op,byte[] data) implements CustomPacketPayload {
        public static final Type<Stream> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"online_stream"));
        public static final StreamCodec<RegistryFriendlyByteBuf,Stream> CODEC=StreamCodec.of((b,p)->{b.writeInt(p.id);b.writeByte(p.op);b.writeByteArray(p.data);},
            b->new Stream(b.readInt(),b.readByte(),b.readByteArray(OnlineProtocol.MAX_CHUNK)));
        public Type<Stream> type(){return TYPE;}
    }
    /** Client to server: whether this player is currently Steve, and in which native world. */
    public record View(boolean steve,int world) implements CustomPacketPayload {
        public static final Type<View> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"online_view"));
        public static final StreamCodec<RegistryFriendlyByteBuf,View> CODEC=StreamCodec.of((b,p)->{b.writeBoolean(p.steve);b.writeInt(p.world);},
            b->new View(b.readBoolean(),b.readInt()));
        public Type<View> type(){return TYPE;}
    }
    /** Server to the others: a player's view, keyed by their Minecraft identity and online nickname. */
    public record PlayerView(UUID player,String name,boolean steve,int world) implements CustomPacketPayload {
        public static final Type<PlayerView> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"online_player_view"));
        public static final StreamCodec<RegistryFriendlyByteBuf,PlayerView> CODEC=StreamCodec.of((b,p)->{
            b.writeLong(p.player.getMostSignificantBits());b.writeLong(p.player.getLeastSignificantBits());b.writeUtf(p.name,16);b.writeBoolean(p.steve);b.writeInt(p.world);
        },b->new PlayerView(new UUID(b.readLong(),b.readLong()),b.readUtf(16),b.readBoolean(),b.readInt()));
        public Type<PlayerView> type(){return TYPE;}
    }

    private static volatile String key;
    private static volatile int mode,hostPort;
    private static volatile UUID host;
    private static final Map<UUID,Map<Integer,OnlinePipe>> pipes=new ConcurrentHashMap<>();
    private static final Map<UUID,Integer> viewTicks=new HashMap<>();

    public static void init(){
        PayloadTypeRegistry.serverboundPlay().register(Host.TYPE,Host.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Session.TYPE,Session.CODEC);
        PayloadTypeRegistry.serverboundPlay().register(Stream.TYPE,Stream.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Stream.TYPE,Stream.CODEC);
        PayloadTypeRegistry.serverboundPlay().register(View.TYPE,View.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(PlayerView.TYPE,PlayerView.CODEC);
        ServerPlayNetworking.registerGlobalReceiver(Host.TYPE,(p,c)->c.server().execute(()->host(c.player(),p)));
        ServerPlayNetworking.registerGlobalReceiver(Stream.TYPE,(p,c)->stream(c.player(),p));
        ServerPlayNetworking.registerGlobalReceiver(View.TYPE,(p,c)->c.server().execute(()->view(c.player(),p)));
        ServerPlayConnectionEvents.JOIN.register((handler,sender,server)->server.execute(()->{if(key!=null)configure(handler.getPlayer());}));
        ServerPlayConnectionEvents.DISCONNECT.register((handler,server)->{
            var id=handler.getPlayer().getUUID();closeAll(id);viewTicks.remove(id);
            if(id.equals(host))clear();
        });
        ServerLifecycleEvents.SERVER_STOPPED.register(server->clear());
    }
    private static void clear(){
        key=null;host=null;mode=0;hostPort=0;viewTicks.clear();
        for(var id:new ArrayList<>(pipes.keySet()))closeAll(id);
    }
    private static void host(ServerPlayer sender,Host p){
        if(!SkyNet.isHost(sender)||!sender.level().getServer().getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME))return;
        if(!OnlineProtocol.validKey(p.key)||!OnlineProtocol.validMode(p.mode)||!OnlineProtocol.validPort(p.port))return;
        if(key!=null&&!key.equals(p.key))return; // One session per world; the host's saved key never changes.
        boolean changed=key==null||mode!=p.mode;
        key=p.key;mode=p.mode;host=sender.getUUID();
        if(p.port>0)hostPort=p.port;
        if(changed)for(var player:sender.level().getServer().getPlayerList().getPlayers())configure(player);
    }
    private static void configure(ServerPlayer player){
        if(!ServerPlayNetworking.canSend(player,Session.TYPE)){
            player.connection.disconnect(Component.literal("This SoHCraft world uses online co-op; update to SoHCraft 0.3.3 or newer."));return;
        }
        ServerPlayNetworking.send(player,new Session(player.getUUID().equals(host)?Proto.COOP_HOST:Proto.COOP_GUEST,key,mode));
    }
    private static void stream(ServerPlayer sender,Stream p){
        var id=sender.getUUID();
        if(!OnlineProtocol.validStream(p.id,p.op,p.data)||key==null||id.equals(host))return;
        var own=pipes.computeIfAbsent(id,k->new ConcurrentHashMap<>());
        switch(p.op){
            case OnlineProtocol.OPEN->{
                if(hostPort==0||own.size()>=OnlineProtocol.MAX_STREAMS_PER_PLAYER||own.containsKey(p.id)){send(sender,new Stream(p.id,OnlineProtocol.CLOSE,new byte[0]));return;}
                own.put(p.id,OnlinePipe.connect(hostPort,new OnlinePipe.Sink(){
                    public void data(byte[] bytes){send(sender,new Stream(p.id,OnlineProtocol.DATA,bytes));}
                    public void closed(){own.remove(p.id);send(sender,new Stream(p.id,OnlineProtocol.CLOSE,new byte[0]));}
                }));
            }
            case OnlineProtocol.DATA->{var pipe=own.get(p.id);if(pipe!=null)pipe.write(p.data);}
            case OnlineProtocol.CLOSE->{var pipe=own.remove(p.id);if(pipe!=null)pipe.remoteClosed();}
            default->{}
        }
    }
    private static void send(ServerPlayer player,CustomPacketPayload payload){
        if(!player.hasDisconnected()&&ServerPlayNetworking.canSend(player,payload.type()))ServerPlayNetworking.send(player,payload);
    }
    private static void view(ServerPlayer sender,View p){
        var server=sender.level().getServer();int tick=server.getTickCount();
        if(key==null||tick-viewTicks.getOrDefault(sender.getUUID(),-100)<4)return;
        viewTicks.put(sender.getUUID(),tick);
        var out=new PlayerView(sender.getUUID(),sender.getName().getString(),p.steve,p.world);
        for(var player:server.getPlayerList().getPlayers())if(!player.getUUID().equals(sender.getUUID()))send(player,out);
    }
    private static void closeAll(UUID id){
        var own=pipes.remove(id);if(own==null)return;
        for(var pipe:own.values())pipe.remoteClosed();
    }
}
