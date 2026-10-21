package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.ZeldaItems;
import dev.sohcraft.link.Proto;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.server.level.ServerPlayer;

/** Actual native actions/scene exit with continuous interpolated-present observation. */
public final class PresentationProbe implements ClientModInitializer {
    int tick,phase,since,gold;boolean done,seenHook;CompletableFuture<Void> pending;
    static void report(String s){try{Files.writeString(Path.of("presentation-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    static void check(boolean ok,String s){if(!ok)throw new IllegalStateException(s);report("PASS "+s);}
    static double d(JsonObject s,String k){return s.get(k).getAsDouble();}
    static int n(JsonObject s,String k){return s.get(k).getAsInt();}
    static boolean b(JsonObject s,String k){return s.get(k).getAsBoolean();}
    static void key(int bits)throws Exception{Files.writeString(Path.of("../game/presentation-key.txt"),""+bits);}
    static void command(String s)throws Exception{Files.writeString(Path.of("../game/presentation-command.txt"),s);}
    void next(){phase++;since=tick;report("PHASE "+phase);}
    void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> work){var uuid=mc.player.getUUID();pending=new CompletableFuture<>();mc.getSingleplayerServer().execute(()->{try{work.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(uuid));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});}
    static void walk(Minecraft mc,double dx,double dz){double a=Math.toRadians(mc.player.getYRot()),f=-Math.sin(a)*dx+Math.cos(a)*dz,l=Math.cos(a)*dx+Math.sin(a)*dz;mc.options.keyUp.setDown(f>.4);mc.options.keyDown.setDown(f<-.4);mc.options.keyLeft.setDown(l>.4);mc.options.keyRight.setDown(l<-.4);}
    static void stable(JsonObject s,String label){check(n(s,"bodyErrors")==0,label+" never exposes Link in any sampled present");check(n(s,"cameraErrors")==0,label+" keeps the actual Minecraft eye in every free-camera present");}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
        try{
            if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
            var file=Path.of("../game/presentation-state.json");if(!Files.exists(file))return;
            JsonObject s;try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException transientRead){return;}
            ++tick;int elapsed=tick-since;
            if(tick%30==0)report("STATE "+phase+" "+s+" client="+mc.player.position());
            if(elapsed>900)throw new IllegalStateException("Timeout phase "+phase+" "+s);
            if(n(s,"health")<=0)throw new IllegalStateException("Native health lost "+s);
            if(phase==0&&tick>40&&b(s,"driving")){
                check(n(s,"scene")==0x52&&Math.abs(d(s,"y")-d(s,"floor"))<2,"original Kakariko entrance has safe native floor");
                check(b(s,"avatarReady"),"first-person Minecraft already supplies a warm Steve body");gold=n(s,"gold");command("position 1035 260 600 90");next();
            }else if(phase==1&&b(s,"driving")&&elapsed>25){walk(mc,-1,0);next();}
            else if(phase==2&&elapsed>22){walk(mc,0,0);mc.options.keyShift.setDown(true);next();}
            else if(phase==3&&elapsed>15){key(1);next();}
            else if(phase==4&&b(s,"vault")){key(0);check(true,"crouch plus Space runs the actual narrow-fence vault");next();}
            else if(phase==5&&elapsed>20&&!b(s,"vault")&&b(s,"driving")){
                check(Math.abs(d(s,"y")-320)<2&&n(s,"vaultSamples")>3,"actual vault reaches the original fence through multiple presents");stable(s,"Vault and control handoff");mc.options.keyShift.setDown(false);walk(mc,1,0);next();
            }else if(phase==6){walk(mc,1,0);if(elapsed>6)walk(mc,0,0);if(elapsed>35&&b(s,"driving")&&(n(s,"flags")&Proto.MC_ON_GROUND)!=0){check(n(s,"fallSamples")>3,"real Minecraft steps off the fence and falls onto native ground");stable(s,"Falling and landing");command("entry");next();}}
            else if(phase==7&&elapsed>30&&b(s,"driving")){job(mc,p->ZeldaItems.equip(p,11));command("target");next();}
            else if(phase==8&&elapsed>35){check(mc.player.getMainHandItem().is(ZeldaItems.ITEMS.get(11)),"real Minecraft equips the longshot");mc.options.keyUse.setDown(true);next();}
            else if(phase==9){
                if(elapsed>=5)mc.options.keyUse.setDown(false);
                seenHook|=b(s,"hook")||n(s,"hookSamples")>0;
                if(elapsed>90&&b(s,"driving")&&!b(s,"hook")){
                    check(seenHook&&n(s,"hookSamples")>3,"original hookshot target produces native pull and recovery");stable(s,"Hookshot pull, recovery and control handoff");command("token");next();
                }
            }else if(phase==10&&b(s,"textActive")){
                check(n(s,"gold")>gold,"original Skulltula actor collision awards its native token");check(b(s,"hidden")&&b(s,"nativeView"),"native pickup text uses Zelda view with Steve replacing Link");next();
            }else if(phase==11){
                key(elapsed>25&&elapsed%14<5?2:0);
                if(elapsed>30&&!b(s,"textActive")&&b(s,"driving")){key(0);check(n(s,"textSamples")>3,"original token message runs and dismisses through native G input");stable(s,"Pickup message and return");command("cinema");next();}
            }else if(phase==12&&elapsed>110&&b(s,"driving")){
                check(n(s,"cinemaSamples")>3,"original timed native subcamera cinematic runs and returns");check(n(s,"avatarSamples")>3,"Steve body actually draws in native pickup/cinematic views");stable(s,"Cinematic and return");command("entry");next();
            }else if(phase==13&&elapsed>30&&b(s,"driving")){walk(mc,-1,0);next();}
            else if(phase==14){
                if(n(s,"scene")==0x51&&b(s,"driving")){walk(mc,0,0);check(n(s,"transitionSamples")>0,"actual Kakariko-to-Hyrule Field loading zone completes");stable(s,"Native loading zone");next();}else walk(mc,-1,0);
            }else if(phase==15&&elapsed>20){check(b(s,"avatarReady"),"Steve body is warm after destination terrain/teleport acknowledgement");key(4);next();}
            else if(phase==16&&elapsed>5){key(0);check(!b(s,"enabled")&&!b(s,"hidden"),"explicit F8 native control restores Link");next();}
            else if(phase==17&&elapsed>6){key(4);next();}
            else if(phase==18&&elapsed>6){key(0);if(b(s,"enabled")&&b(s,"driving")){
                check(b(s,"hidden")&&!b(s,"nativeView"),"explicit F8 Minecraft control restores Steve and his camera");
                check(n(s,"samples")>100&&n(s,"cameraSamples")>100,"continuous observer covers native draws and interpolated presents");
                check(n(s,"oldBodyOff")>0,"same live states reproduce body exposure under the previous policy");stable(s,"Entire action and transition run");
                var pos=mc.player.position();job(mc,p->check(p.position().distanceTo(pos)<.15,"actual client and integrated server agree after all handoffs"));report("FINAL "+s);next();
            }}else if(phase==19){done=true;report("DONE actual state handoffs, vault, fall, hookshot, pickup, cinematic, loading zone and F8");mc.stop();}
        }catch(Throwable e){done=true;walk(mc,0,0);mc.options.keyUse.setDown(false);mc.options.keyShift.setDown(false);try{key(0);}catch(Exception ignored){}report("FAIL "+e);e.printStackTrace();}
    });}
}
