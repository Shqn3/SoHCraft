package dev.sohcraft.net;

import com.google.gson.*;
import dev.sohcraft.SoHCraft;
import java.util.*;
import net.fabricmc.fabric.api.networking.v1.*;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerLifecycleEvents;
import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import net.minecraft.resources.Identifier;
import net.minecraft.server.level.ServerPlayer;

/** Server-thread Anchor room: one Minecraft session, one host snapshot, bounded progress queue. */
public final class AnchorRelay {
    public record Control(int role,int client,String key,int nonce) implements CustomPacketPayload {
        public static final Type<Control> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"anchor_control"));
        public static final StreamCodec<RegistryFriendlyByteBuf,Control> CODEC=StreamCodec.of((b,p)->{b.writeInt(p.role);b.writeInt(p.client);b.writeUtf(p.key,36);b.writeInt(p.nonce);},
            b->new Control(b.readInt(),b.readInt(),b.readUtf(36),b.readInt()));
        public Type<Control> type(){return TYPE;}
    }
    public record Packet(String key,String data) implements CustomPacketPayload {
        public static final Type<Packet> TYPE=new Type<>(Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,"anchor_packet"));
        public static final StreamCodec<RegistryFriendlyByteBuf,Packet> CODEC=StreamCodec.of((b,p)->{b.writeUtf(p.key,36);b.writeUtf(p.data,AnchorProtocol.MAX_BYTES);},
            b->new Packet(b.readUtf(36),b.readUtf(AnchorProtocol.MAX_BYTES)));
        public Type<Packet> type(){return TYPE;}
    }
    private static String key;
    private static int nextId=2;
    private static int nonce;
    private static UUID host;
    private static final Map<UUID,Integer> ids=new LinkedHashMap<>();
    private static final Map<UUID,JsonObject> states=new HashMap<>();
    private static final Map<UUID,Integer> poseTicks=new HashMap<>();
    public static void init(){
        PayloadTypeRegistry.serverboundPlay().register(Control.TYPE,Control.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Control.TYPE,Control.CODEC);
        PayloadTypeRegistry.serverboundPlay().register(Packet.TYPE,Packet.CODEC);
        PayloadTypeRegistry.clientboundPlay().register(Packet.TYPE,Packet.CODEC);
        ServerPlayNetworking.registerGlobalReceiver(Control.TYPE,(p,c)->c.server().execute(()->{
            if(p.role!=1||!SkyNet.isHost(c.player())||!AnchorProtocol.validKey(p.key)
                ||!c.server().getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME))return;
            if(key!=null&&!key.equals(p.key))return;
            if(key==null)nonce=new java.security.SecureRandom().nextInt(Integer.MAX_VALUE-1)+1;
            key=p.key;host=c.player().getUUID();
            for(var player:c.server().getPlayerList().getPlayers())configure(player);
        }));
        ServerPlayNetworking.registerGlobalReceiver(Packet.TYPE,(p,c)->c.server().execute(()->accept(c.player(),p)));
        ServerPlayConnectionEvents.JOIN.register((handler,sender,server)->{if(key!=null)configure(handler.getPlayer());});
        ServerPlayConnectionEvents.DISCONNECT.register((handler,server)->{
            var id=handler.getPlayer().getUUID();ids.remove(id);states.remove(id);poseTicks.remove(id);
            if(id.equals(host)){clear();return;}broadcastStates(server.getPlayerList().getPlayers());
        });
        ServerLifecycleEvents.SERVER_STOPPED.register(server->clear());
    }
    private static void clear(){key=null;host=null;nextId=2;ids.clear();states.clear();poseTicks.clear();}
    private static void configure(ServerPlayer player){
        if(!ServerPlayNetworking.canSend(player,Control.TYPE)){
            player.connection.disconnect(net.minecraft.network.chat.Component.literal("This SoHCraft co-op session requires SoHCraft 0.2.19 on both sides."));return;
        }
        int id=ids.computeIfAbsent(player.getUUID(),uuid->uuid.equals(host)?1:nextId++);
        ServerPlayNetworking.send(player,new Control(id==1?1:2,id,key,nonce));
    }
    private static void send(ServerPlayer player,JsonObject packet){
        if(player!=null&&ServerPlayNetworking.canSend(player,Packet.TYPE))ServerPlayNetworking.send(player,new Packet(key,packet.toString()));
    }
    private static void broadcastStates(List<ServerPlayer> players){
        if(key==null)return;
        for(var receiver:players){var array=new JsonArray();
            for(var entry:states.entrySet()){var state=entry.getValue().deepCopy();state.addProperty("self",entry.getKey().equals(receiver.getUUID()));array.add(state);}
            var p=new JsonObject();p.addProperty("type","ALL_CLIENT_STATE");p.add("state",array);p.addProperty("sohcraftSession",key);p.addProperty("sohcraftNonce",nonce);send(receiver,p);}
    }
    private static boolean ready(UUID id){return id.equals(host)||states.containsKey(host)&&states.containsKey(id)&&AnchorProtocol.compatible(states.get(host),states.get(id));}
    private static void accept(ServerPlayer sender,Packet packet){
        var uuid=sender.getUUID();if(key==null||!key.equals(packet.key)||!ids.containsKey(uuid))return;
        var input=AnchorProtocol.parse(packet.data);if(input==null)return;
        if(!AnchorProtocol.nonceMatches(input,nonce))return;
        var p=AnchorProtocol.stamp(input,key,ids.get(uuid));String type=p.get("type").getAsString();
        var server=sender.level().getServer();var hostPlayer=server.getPlayerList().getPlayer(host);
        if(type.equals("UPDATE_CLIENT_STATE")){
            if(!p.has("state")||!p.get("state").isJsonObject())return;
            var state=p.getAsJsonObject("state");if(!AnchorProtocol.validState(state))return;
            state.addProperty("name",sender.getName().getString());state.addProperty("clientId",ids.get(uuid));
            state.addProperty("online",true);state.addProperty("teamId","sohcraft");states.put(uuid,state);
            broadcastStates(server.getPlayerList().getPlayers());
            // Either native game may finish loading first. Retry when the host
            // publishes its state so a guest never waits for a scene change.
            boolean snapshot=false;
            for(var player:server.getPlayerList().getPlayers())if(!player.getUUID().equals(host)&&states.containsKey(player.getUUID())
                &&(uuid.equals(host)||player.getUUID().equals(uuid))){
                if(ready(player.getUUID()))snapshot=true;
                else if(states.containsKey(host))player.sendSystemMessage(net.minecraft.network.chat.Component.literal("Anchor: load the same Zelda quest type and randomizer seed as the host."));
            }
            if(snapshot){var request=new JsonObject();request.addProperty("type","REQUEST_TEAM_STATE");request.addProperty("sohcraftSession",key);request.addProperty("sohcraftNonce",nonce);send(hostPlayer,request);}
            return;
        }
        if(!ready(uuid))return;
        if(type.equals("PLAYER_UPDATE")){
            int tick=server.getTickCount();if(poseTicks.getOrDefault(uuid,-1)==tick)return;
            poseTicks.put(uuid,tick);p.addProperty("sohcraftUuid",uuid.toString());
            for(var player:server.getPlayerList().getPlayers())if(!player.getUUID().equals(uuid)&&ready(player.getUUID()))send(player,p);
            return;
        }
        if(type.equals("ALL_CLIENT_STATE"))return; // Only this relay may publish client membership.
        if(type.equals("REQUEST_TEAM_STATE")){
            send(hostPlayer,p);return;
        }
        if(type.equals("UPDATE_TEAM_STATE")){
            if(!uuid.equals(host)||!p.has("state"))return; // Guests cannot replace the authoritative full save.
            for(var player:server.getPlayerList().getPlayers())if(!player.getUUID().equals(host)&&ready(player.getUUID()))send(player,p);
            return;
        }
        for(var player:server.getPlayerList().getPlayers())if(!player.getUUID().equals(uuid)&&ready(player.getUUID()))send(player,p);
    }
}
