package dev.sohcraft.tests;
import dev.sohcraft.link.*;
import dev.sohcraft.client.*;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
public final class E4mcProbe implements ClientModInitializer {
    private boolean hosted,ready,stopped,done;private int ticks,stopTick;private String domain;
    private static void report(boolean ok,String message){
        try{Files.writeString(Path.of("sohcraft-e4mc-probe.log"),(ok?"PASS ":"FAIL ")+message+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    private static Object session() throws Exception{return Class.forName("link.e4mc.E4mcClient").getField("session").get(null);}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyLink.active())return;
        var sky=new SkyLink.SkyState();if(!SkyLink.readSkyState(sky)||!sky.inGame())return;
        var server=mc.getSingleplayerServer();
        try{
            if(!hosted){if(++ticks<80)return;
                report(net.fabricmc.loader.api.FabricLoader.getInstance().isModLoaded("e4mc"),"supplied e4mc mod loads with authenticated Minecraft 26.3 and actual SoH");
                MultiplayerSession.host();hosted=true;ticks=0;
                report(server.isPublished()&&server.usesAuthentication(),"production host opens LAN with authentication enabled");
            }else{
                ticks++;
                var field=MultiplayerSession.class.getDeclaredField("domain");field.setAccessible(true);
                String address=(String)field.get(null);Object session=session();
                String state=session==null?"NONE":session.getClass().getField("state").get(session).toString();
                if(!ready&&address!=null&&state.equals("STARTED")){
                    domain=address;ready=true;stopTick=ticks+1800;
                    report(true,"e4mc tunnel starts and production chat hook captures domain "+domain);
                    Files.writeString(Path.of("sohcraft-e4mc-domain.txt"),domain);
                    MultiplayerSession.status();
                }
                if(ready&&!stopped&&ticks>stopTick){
                    var method=MultiplayerSession.class.getDeclaredMethod("tunnelCommand",String.class);method.setAccessible(true);method.invoke(null,"stop");stopped=true;
                }else if(stopped&&state.equals("STOPPED")){
                    report(true,"production stop command closes the internet tunnel");
                    report(server.usesAuthentication(),"authentication stays enabled through tunnel lifecycle");
                    report(true,"DONE actual SoH Prism e4mc hosting");done=true;
                }else if(!ready&&ticks>2400){
                    report(false,"e4mc tunnel did not start state="+state);done=true;
                }
            }
        }catch(Exception e){report(false,"e4mc test exception "+e);done=true;}
    });}
}
