package dev.sohcraft.client;

import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.fabric.api.client.networking.v1.*;
import net.minecraft.client.Minecraft;
import net.minecraft.network.chat.Component;

/** Client thread owns the mapping. Fabric networking owns the remote session. */
public final class AnchorClient {
    private static String key="";
    private static int role,client,nonce,epoch=1,generation=-1,lastStatus=-1;
    private static final ArrayDeque<String> incoming=new ArrayDeque<>();
    private static final Map<Integer,String> incomingPoses=new LinkedHashMap<>();
    private static final RemotePlayers remotePlayers=new RemotePlayers();
    public static boolean rendersNativeLink(UUID uuid,int world){return remotePlayers.nativeLink(uuid,world,System.currentTimeMillis());}
    public static void init(){
        ClientPlayNetworking.registerGlobalReceiver(AnchorRelay.Control.TYPE,(p,c)->c.client().execute(()->{
            if(p.role()<1||p.role()>2||p.client()<1||p.nonce()<=0||!AnchorProtocol.validKey(p.key()))return;
            if(role==p.role()&&client==p.client()&&nonce==p.nonce()&&key.equals(p.key()))return;
            role=p.role();client=p.client();nonce=p.nonce();key=p.key();epoch++;incoming.clear();incomingPoses.clear();remotePlayers.clear();lastStatus=-1;
        }));
        ClientPlayNetworking.registerGlobalReceiver(AnchorRelay.Packet.TYPE,(p,c)->c.client().execute(()->{
            var parsed=AnchorProtocol.parse(p.data());
            if(!key.equals(p.key())||parsed==null||!AnchorProtocol.nonceMatches(parsed,nonce))return;
            if(parsed.get("type").getAsString().equals("PLAYER_UPDATE")){
                remotePlayers.accept(parsed,System.currentTimeMillis());
                if(incomingPoses.size()<64)incomingPoses.put(parsed.get("clientId").getAsInt(),p.data());
                return;
            }
            if(incoming.size()>=512)return;
            incoming.add(p.data());
        }));
        ClientPlayConnectionEvents.DISCONNECT.register((handler,mc)->{role=0;client=0;key="";epoch++;incoming.clear();incomingPoses.clear();remotePlayers.clear();lastStatus=-1;});
    }
    public static void host(){
        var mc=Minecraft.getInstance();if(!SkyLink.active()||!ClientPlayNetworking.canSend(AnchorRelay.Control.TYPE))return;
        try{
            Path config=mc.gameDirectory.toPath().resolve("config/sohcraft-coop-key.txt");String saved;
            if(Files.exists(config))saved=Files.readString(config).trim();
            else{Files.createDirectories(config.getParent());saved=UUID.randomUUID().toString();Files.writeString(config,saved,StandardOpenOption.CREATE_NEW);}
            if(!AnchorProtocol.validKey(saved))throw new IllegalArgumentException("Invalid saved co-op key in "+config);
            ClientPlayNetworking.send(new AnchorRelay.Control(1,1,saved,0));
        }catch(Exception e){mc.gui.hud.getChat().addClientSystemMessage(Component.literal("Anchor setup failed: "+e.getMessage()));}
    }
    public static void tick(Minecraft mc){
        var memory=SkyLink.anchorMemory();if(memory==null)return;
        int current=SkyLink.generation();if(current!=generation){generation=current;epoch++;lastStatus=-1;}
        AnchorMemory.control(memory,role,client,epoch,key,nonce);
        if(role==0){String ignored;while((ignored=AnchorMemory.read(memory,Proto.OFF_ANCHOR_TO_MC,Proto.ANCHOR_RING_BYTES))!=null){}return;}
        int status=AnchorMemory.status(memory,epoch);
        if(status!=lastStatus&&mc.player!=null){lastStatus=status;
            mc.gui.hud.getChat().addClientSystemMessage(Component.literal(switch(status){
                case 2->"Anchor connected. Zelda progress uses Game/CoopSaves; restart SoH to return to solo saves.";
                case 3->"Anchor could not start. Check the SoH log; your solo saves are preserved.";
                default->"Anchor: load a Zelda save to start co-op.";}));}
        for(int i=0;i<64&&!incoming.isEmpty()&&AnchorMemory.write(memory,Proto.OFF_ANCHOR_TO_SOH,Proto.ANCHOR_RING_BYTES,incoming.peek());i++)incoming.remove();
        if(incoming.isEmpty())for(var it=incomingPoses.entrySet().iterator();it.hasNext();){
            if(!AnchorMemory.write(memory,Proto.OFF_ANCHOR_TO_SOH,Proto.ANCHOR_RING_BYTES,it.next().getValue()))break;
            it.remove();
        }
        for(int i=0;i<64;i++){String data=AnchorMemory.read(memory,Proto.OFF_ANCHOR_TO_MC,Proto.ANCHOR_RING_BYTES);if(data==null)break;
            var p=AnchorProtocol.parse(data);
            if(p!=null&&p.has("sohcraftSession")&&key.equals(p.get("sohcraftSession").getAsString())&&ClientPlayNetworking.canSend(AnchorRelay.Packet.TYPE))
                ClientPlayNetworking.send(new AnchorRelay.Packet(key,data));}
    }
}
