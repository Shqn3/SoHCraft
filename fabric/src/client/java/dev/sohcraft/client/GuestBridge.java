package dev.sohcraft.client;

import dev.sohcraft.combat.*;
import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.*;
import dev.sohcraft.net.*;
import net.fabricmc.fabric.api.client.networking.v1.*;
import net.minecraft.client.Minecraft;

public final class GuestBridge {
    private static HealthExchange.Snapshot health=new HealthExchange.Snapshot(0,0,0);
    private static int ticks,selected=-1,offhand=-2,session;
    private static TeleportPose teleport;
    private static boolean teleported;
    private static long retryAt;
    public static void init(){
        PlayerBridge.surfaceReporter=(arrow,player,point,hookable)->{
            var mc=Minecraft.getInstance();var inv=InventorySnapshot.read();
            if(!mc.isLocalServer() && inv!=null && ClientPlayNetworking.canSend(BridgePackets.Surface.TYPE))
                ClientPlayNetworking.send(new BridgePackets.Surface(inv.session(),arrow.getId(),(float)point.x,(float)point.y,(float)point.z,hookable));
        };
        ClientPlayConnectionEvents.DISCONNECT.register((handler,minecraft)->{
            health=new HealthExchange.Snapshot(0,0,0);session=0;selected=-1;offhand=-2;
            teleport=null;teleported=false;retryAt=0;
        });
        ClientPlayNetworking.registerGlobalReceiver(BridgePackets.Teleported.TYPE,(p,c)->{
            if(teleport!=null&&p.session()==teleport.session()&&p.sequence()==teleport.sequence())teleported=true;
        });
        ClientPlayNetworking.registerGlobalReceiver(BridgePackets.Event.TYPE,(p,c)->{
            var inv=InventorySnapshot.read();
            if(!c.client().isLocalServer() && inv!=null && inv.session()==p.session() && p.allowed())
                SkyLink.pushEvent(p.kind(),p.id(),p.a(),p.b(),p.c(),p.d(),p.flags(),p.extra());
        });
        ClientPlayNetworking.registerGlobalReceiver(BridgePackets.Health.TYPE,(p,c)->health=p.state());
    }
    public static HealthExchange.Snapshot health(Minecraft mc){return mc.isLocalServer()?SharedHealth.snapshot():health;}
    public static boolean requestTeleport(int sequence,double x,double y,double z,float yaw,float pitch){
        var state=NativeState.read();if(state==null||!state.valid())return false;
        if(!ClientPlayNetworking.canSend(BridgePackets.Teleport.TYPE)) {
            Minecraft.getInstance().player.connection.getConnection().disconnect(net.minecraft.network.chat.Component.literal("Guest scene loading requires SoHCraft 0.2.19 on both PCs. Update the host and guest."));
            return false;
        }
        teleport=new TeleportPose(state.inventory().session(),sequence,x,y,z,yaw,pitch);teleported=false;
        sendTeleport(state);return true;
    }
    private static void sendTeleport(NativeState state){
        if(teleport==null||teleport.session()!=state.inventory().session())return;
        ClientPlayNetworking.send(new BridgePackets.Teleport(state,teleport));retryAt=System.currentTimeMillis()+2000;
    }
    public static boolean teleportReady(Minecraft mc,int sequence){
        return mc.isLocalServer() || teleport!=null&&teleported&&teleport.sequence()==sequence;
    }
    public static void tick(Minecraft mc){
        SkyCombat.localPlayerId=mc.player==null?null:mc.player.getUUID();
        SkyCombat.localGuest=!mc.isLocalServer();
        if(mc.player==null||mc.isLocalServer()||!SkyLink.active()||!ClientPlayNetworking.canSend(BridgePackets.State.TYPE))return;
        var state=NativeState.read();
        if(state==null||!state.valid())return;
        if(teleport!=null&&!teleported&&System.currentTimeMillis()>=retryAt)sendTeleport(state);
        if(++ticks%2==0)ClientPlayNetworking.send(new BridgePackets.State(state));
        var inv=state.inventory();
        if(session!=inv.session()){session=inv.session();selected=-1;offhand=-2;}
        var hand=mc.player.getMainHandItem();var shield=mc.player.getOffhandItem();
        int main=hand.getItem() instanceof dev.sohcraft.item.ZeldaItem z?z.definition.id():255;
        int off=shield.getItem() instanceof dev.sohcraft.item.ZeldaItem z&&z.definition.shield()?z.definition.id():255;
        if(main!=selected){selected=main;SkyLink.pushEvent(Proto.EV_ZELDA_ITEM,main,0,0,0,0,1);}
        if(off!=offhand){offhand=off;SkyLink.pushEvent(Proto.EV_ZELDA_ITEM,off,0,0,0,0,16);}
    }
}
