package dev.sohcraft.tests;
import dev.sohcraft.client.SkyClient;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.phys.Vec3;
import java.nio.file.*;
public final class ReDeadSettingsProbe implements ClientModInitializer {
    private final String mode=System.getProperty("sohcraft.testMarketSetting", "on");
    private final boolean noFreeze=mode.equals("default") || mode.equals("cheat");
    private int tick,freezeTicks,after; private boolean frozen,done; private Vec3 initial,anchor;
    private net.minecraft.client.gui.screens.Screen preview;
    private static void keys(net.minecraft.client.Minecraft mc,boolean down){
        // Match the fixed native look using ordinary Minecraft key bindings.
        double a=Math.toRadians(mc.player.getYRot());
        mc.options.keyUp.setDown(down&&Math.cos(a)<-0.4);
        mc.options.keyDown.setDown(down&&Math.cos(a)>0.4);
        mc.options.keyLeft.setDown(down&&Math.sin(a)<-0.4);
        mc.options.keyRight.setDown(down&&Math.sin(a)>0.4);
    }
    private static synchronized void report(String text){try{Files.writeString(Path.of("redead-walk-client.log"),text+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    public void onInitializeClient(){ClientTickEvents.END_CLIENT_TICK.register(mc->{
        if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked()||SkyClient.sky().loading())return;
        var sky=SkyClient.sky();var p=mc.player;++tick;
        double localZ=p.getZ()-(sky.worldId/64)*2048.0;
        boolean market=(sky.worldId&255)==0x22;
        if(tick==20) {
            try {
                var path=dev.sohcraft.client.GameplayConfig.PATH;
                boolean old=dev.sohcraft.client.GameplayConfig.marketReDeadFreeze();
                if(mode.equals("default") && (old || Files.exists(path)))throw new Exception("Fresh config must be absent and OFF");
                if((mode.equals("reload") || mode.equals("cheat")) && !old)throw new Exception("Saved ON choice was not reloaded");
                var screen=new dev.sohcraft.client.item.SoHCraftModMenu().getModConfigScreenFactory().create(null);
                mc.gui.setScreen(screen);
                if(!(screen instanceof dev.sohcraft.client.SoHCraftSettingsScreen))throw new Exception("Wrong configuration screen");
                var button=screen.children().stream().filter(c->c instanceof net.minecraft.client.gui.components.Button b && b.getMessage().getString().startsWith("Castle Town ReDead freezing:")).map(c->(net.minecraft.client.gui.components.Button)c).findFirst().orElseThrow();
                if(!button.getMessage().getString().endsWith(old?"ON":"OFF"))throw new Exception("Wrong toggle label");
                report("PASS Mod Menu opens real settings widgets with correct saved toggle label");
                if(mode.equals("default")) {
                    report("PASS fresh Minecraft gameplay setting is OFF without creating a config file");
                    button.onPress(new net.minecraft.client.input.KeyEvent(40,13,0));
                    button.onPress(new net.minecraft.client.input.KeyEvent(40,13,0));
                } else if(mode.equals("on")) {
                    if(old)throw new Exception("ON test expects the prior saved OFF choice");
                    button.onPress(new net.minecraft.client.input.KeyEvent(40,13,0));
                }
                boolean expected=!mode.equals("default");
                if(dev.sohcraft.client.GameplayConfig.marketReDeadFreeze()!=expected || dev.sohcraft.config.GameplaySettings.load(path).marketReDeadFreeze()!=expected)throw new Exception("UI choice failed to save/apply");
                report("PASS actual settings button and disk reload agree with choice "+expected);
                var itemButton=screen.children().stream().filter(c->c instanceof net.minecraft.client.gui.components.Button b && b.getMessage().getString().equals("Item view models...")).map(c->(net.minecraft.client.gui.components.Button)c).findFirst().orElseThrow();
                itemButton.onPress(new net.minecraft.client.input.KeyEvent(40,13,0));
                if(!(mc.gui.screen() instanceof dev.sohcraft.client.item.ItemViewSettingsScreen))throw new Exception("Item editor did not open");
                mc.gui.screen().onClose();
                if(mc.gui.screen()!=screen)throw new Exception("Item editor returned to wrong screen");
                report("PASS item view editor opens and returns without changing its settings");
                preview=screen;
            } catch(Exception error) {report("FAIL settings UI: "+error+"; DONE");done=true;return;}
        }
        if(tick==23 && preview!=null) {
            net.minecraft.client.Screenshot.grab(mc, false);
            preview.onClose(); preview=null;
        }
        if(market&&tick==60){
            double x=(sky.worldId%64)*2048.0+247/40.0,z=(sky.worldId/64)*2048.0-260/40.0;
            double floor=dev.sohcraft.client.SkyCollider.groundAt(x,0,z,0.2);
            if(Double.isNaN(floor)||Math.abs(floor)>0.05){report("FAIL unsafe Market test floor; DONE");done=true;return;}
            p.setPos(x,floor,z);p.setDeltaMovement(Vec3.ZERO);
            var id=p.getUUID();mc.getSingleplayerServer().execute(()->{var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(id);if(sp!=null){sp.teleportTo(x,floor,z);sp.connection.resetPosition();}});
            report("PASS actual streamed Market floor verified before approach");
        }
        if(tick==80){initial=p.position();report("START feet="+initial+" ground="+p.onGround()+" sky="+sky.flags);}
        if(tick>80&&!frozen)keys(mc,localZ*40>(market?-335:535));
        if(tick%10==0&&tick>70)report("TRACE tick="+tick+" ground="+p.onGround()+" z="+(localZ*40)+" sky="+sky.flags);
        if(sky.enemyMovement()){
            if(noFreeze){keys(mc,false);done=true;report("FAIL native freeze bypassed the disable-freeze option; DONE");return;}
            if(!frozen){
                if(tick>=130){keys(mc,false);done=true;report("FAIL late native ownership may be a grab, not a scream; DONE");return;}
                frozen=true;anchor=p.position();report("PASS native enemy movement begins during ReDead scream approach");
                if(market)report((sky.nativeCamera()?"PASS ":"FAIL ")+"original Market fixed camera retained during scream");
            }
            if(++freezeTicks==10){
                report((p.position().distanceTo(anchor)<0.05?"PASS ":"FAIL ")+"Steve remains at the frozen native pose");
                var before=p.position();p.move(net.minecraft.world.entity.MoverType.SELF,new Vec3(0.3,0.2,0.4));
                report((p.position().distanceTo(before)<0.00001?"PASS ":"FAIL ")+"client blocks vanilla movement during scream");
                keys(mc,false);
                var id=p.getUUID();var expected=p.position();mc.getSingleplayerServer().execute(()->{var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(id);if(sp!=null){
                    report((sp.position().distanceTo(expected)<0.1?"PASS ":"FAIL ")+"server agrees with frozen Steve position");
                    var old=sp.position();sp.move(net.minecraft.world.entity.MoverType.SELF,new Vec3(0.3,0.2,0.4));
                    report((sp.position().distanceTo(old)<0.00001?"PASS ":"FAIL ")+"server blocks vanilla movement during scream");
                }});
            }
        } else if(frozen){
            if(++after==1){anchor=p.position();keys(mc,true);report("PASS native freeze timer expires");}
            if(after==6){keys(mc,false);report((p.position().distanceTo(anchor)>0.1?"PASS ":"FAIL ")+"Minecraft walking resumes after scream");done=true;report("DONE ReDead walk test");}
        }
        if(tick==130&&!frozen){keys(mc,false);done=true;report(noFreeze?"PASS disable-freeze option respected during the same approach; DONE ReDead walk test":"FAIL no ReDead scream during ordinary walking approach; DONE");}
        if(tick>=300&&!frozen){keys(mc,false);done=true;report("FAIL no ReDead freeze after ordinary walking; DONE");}
    });}
}
