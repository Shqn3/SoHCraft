package dev.sohcraft.client;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import java.io.IOException;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicInteger;
import net.fabricmc.fabric.api.client.networking.v1.*;
import net.minecraft.client.Minecraft;
import net.minecraft.network.chat.Component;

/**
 * Client half of the ShipwrightOnline session. The client thread owns the mapping; a guest's local
 * relay port carries its game's TCP connection to the host's OOTServer over this Minecraft connection.
 */
public final class OnlineClient {
    private static String key="";
    private static int role,mode,epoch=1,generation=-1,lastState=-1,reportedPort,viewTicks;
    private static boolean lastSteve;
    private static int lastWorld;
    private static ServerSocket relay;
    private static final Map<Integer,OnlinePipe> pipes=new ConcurrentHashMap<>();
    private static final AtomicInteger nextStream=new AtomicInteger(1);
    private static final RemotePlayers remotePlayers=new RemotePlayers();
    public static boolean rendersNativeLink(UUID uuid,int world){return remotePlayers.nativeLink(uuid,world,System.currentTimeMillis());}
    public static void init(){
        ClientPlayNetworking.registerGlobalReceiver(OnlineRelay.Session.TYPE,(p,c)->c.client().execute(()->session(p)));
        ClientPlayNetworking.registerGlobalReceiver(OnlineRelay.Stream.TYPE,(p,c)->stream(p));
        ClientPlayNetworking.registerGlobalReceiver(OnlineRelay.PlayerView.TYPE,(p,c)->c.client().execute(()->
            remotePlayers.accept(p.player(),p.name(),p.steve(),p.world(),System.currentTimeMillis())));
        ClientPlayConnectionEvents.DISCONNECT.register((handler,mc)->mc.execute(()->{reset();role=0;key="";mode=0;epoch++;}));
    }
    /** /sohcraft host: start (or switch the mode of) this world's online co-op session. */
    public static void host(int requestedMode){
        var mc=Minecraft.getInstance();if(!SkyLink.active()||!ClientPlayNetworking.canSend(OnlineRelay.Host.TYPE))return;
        try{
            Path config=mc.gameDirectory.toPath().resolve("config/sohcraft-coop-key.txt");String saved;
            if(Files.exists(config))saved=Files.readString(config).trim();
            else{Files.createDirectories(config.getParent());saved=UUID.randomUUID().toString();Files.writeString(config,saved,StandardOpenOption.CREATE_NEW);}
            if(!OnlineProtocol.validKey(saved))throw new IllegalArgumentException("Invalid saved co-op key in "+config);
            ClientPlayNetworking.send(new OnlineRelay.Host(saved,requestedMode,0));
        }catch(Exception e){say("Online co-op setup failed: "+e.getMessage());}
    }
    public static int mode(){return mode;}
    public static int role(){return role;}
    private static void session(OnlineRelay.Session p){
        if(!OnlineProtocol.validKey(p.key())||!OnlineProtocol.validMode(p.mode())||p.role()<Proto.COOP_HOST||p.role()>Proto.COOP_GUEST)return;
        if(role==p.role()&&key.equals(p.key())){
            if(mode!=p.mode()){mode=p.mode();say("Online co-op mode: "+OnlineProtocol.describe(mode)+".");}
            return;
        }
        reset();
        role=p.role();key=p.key();mode=p.mode();epoch++;lastState=-1;reportedPort=0;
        if(role==Proto.COOP_GUEST)startRelay();
    }
    private static void reset(){
        var socket=relay;relay=null;
        if(socket!=null)try{socket.close();}catch(IOException ignored){}
        for(var pipe:pipes.values())pipe.remoteClosed();
        pipes.clear();remotePlayers.clear();lastState=-1;reportedPort=0;
    }
    // Guest: the local game connects here (OOT_SERVER=127.0.0.1:<port>); each connection becomes one stream.
    private static void startRelay(){
        try{
            var socket=new ServerSocket(0,8,InetAddress.getLoopbackAddress());relay=socket;
            Thread.ofVirtual().name("sohcraft-online-relay").start(()->{
                while(!socket.isClosed()){
                    try{accept(socket.accept());}
                    catch(IOException e){if(!socket.isClosed())SoHCraft.LOG.warn("SoHCraft: online relay accept failed",e);}
                }
            });
        }catch(IOException e){say("Online co-op could not open its local relay: "+e.getMessage());}
    }
    private static void accept(Socket socket) throws IOException {
        if(pipes.size()>=OnlineProtocol.MAX_STREAMS_PER_PLAYER){socket.close();return;}
        int id=nextStream.getAndIncrement();
        var pipe=OnlinePipe.accepted(socket,new OnlinePipe.Sink(){
            public void data(byte[] bytes){send(new OnlineRelay.Stream(id,OnlineProtocol.DATA,bytes));}
            public void closed(){pipes.remove(id);send(new OnlineRelay.Stream(id,OnlineProtocol.CLOSE,new byte[0]));}
        });
        pipes.put(id,pipe);
        send(new OnlineRelay.Stream(id,OnlineProtocol.OPEN,new byte[0]));
    }
    private static void send(OnlineRelay.Stream stream){
        if(ClientPlayNetworking.canSend(OnlineRelay.Stream.TYPE))ClientPlayNetworking.send(stream);
    }
    private static void stream(OnlineRelay.Stream p){
        if(!OnlineProtocol.validStream(p.id(),p.op(),p.data()))return;
        var pipe=pipes.get(p.id());if(pipe==null)return;
        if(p.op()==OnlineProtocol.DATA)pipe.write(p.data());
        else if(p.op()==OnlineProtocol.CLOSE){pipes.remove(p.id());pipe.remoteClosed();}
    }
    private static void say(String message){
        var mc=Minecraft.getInstance();if(mc.player!=null)mc.gui.hud.getChat().addClientSystemMessage(Component.literal(message));
    }
    public static void tick(Minecraft mc){
        var memory=SkyLink.coopMemory();if(memory==null)return;
        int current=SkyLink.generation();if(current!=generation){generation=current;epoch++;lastState=-1;reportedPort=0;}
        var relaySocket=relay;
        int port=role==Proto.COOP_GUEST&&relaySocket!=null?relaySocket.getLocalPort():0;
        CoopMemory.control(memory,role,port,epoch,key,mode);
        CoopMemory.players(memory,mc.getUser().getName(),remotePlayers.steveNames(System.currentTimeMillis()));
        if(role==Proto.COOP_NONE)return;
        var status=CoopMemory.status(memory,epoch);
        if(role==Proto.COOP_HOST&&status.serverPort()>0&&status.serverPort()!=reportedPort&&ClientPlayNetworking.canSend(OnlineRelay.Host.TYPE)){
            reportedPort=status.serverPort();ClientPlayNetworking.send(new OnlineRelay.Host(key,mode,reportedPort));
        }
        if(status.state()!=lastState){lastState=status.state();
            say(switch(status.state()){
                case Proto.COOP_IN_PARTY->"Online co-op ready: "+OnlineProtocol.describe(mode)+". Progress is saved to your normal Zelda save.";
                case Proto.COOP_CONNECTING->role==Proto.COOP_HOST?"Online co-op: starting the server and party...":"Online co-op: joining the host's party...";
                case Proto.COOP_FAILED->"Online co-op could not start. Check the SoH log.";
                default->"Online co-op: load a Zelda save to start.";
            });
        }
        var sky=SkyClient.sky();
        // Climbing, the ocarina and cutscenes still show Steve (Minecraft follows Link there, as on this screen);
        // only F8 Link control shows this player to the others as ShipwrightOnline's Link.
        boolean steve=(sky.flags&Proto.SKY_LINK_CONTROL)==0;int world=sky.worldId;
        if(++viewTicks>=20||steve!=lastSteve||world!=lastWorld){
            viewTicks=0;lastSteve=steve;lastWorld=world;
            if(ClientPlayNetworking.canSend(OnlineRelay.View.TYPE))ClientPlayNetworking.send(new OnlineRelay.View(steve,world));
        }
    }
}
