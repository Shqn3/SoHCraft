package dev.sohcraft.tests;

import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.world.*;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.minecraft.client.CameraType;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.entity.state.ArmedEntityRenderState;
import net.minecraft.core.BlockPos;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.effect.*;
import net.minecraft.world.item.*;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.phys.Vec3;

/** Actual crosshair/mouse-handler mining; observes local, renderer and server swing state. */
public final class TerrainSwingProbe implements ClientModInitializer {
    int tick,phase,since,health,localActive,renderActive,localCycles;
    float lastAnimation;
    volatile boolean sampling;
    volatile int serverActive;
    boolean done;
    BlockPos cell,placed;
    double surfaceY;
    CompletableFuture<Void> pending;
    static void report(String s) { try { Files.writeString(Path.of("terrain-swing-client.log"),s+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND); } catch(Exception e){throw new RuntimeException(e);} }
    static void check(boolean ok,String s) { if(!ok)throw new IllegalStateException(s);report("PASS "+s); }
    static void command(String s) throws Exception { Files.writeString(Path.of("../game/terrain-command.txt"),s); }
    void job(Minecraft mc,java.util.function.Consumer<ServerPlayer> action) {
        pending=mc.getSingleplayerServer().submit(()->{action.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID()));return null;});
    }
    void next(){phase++;since=tick;report("PHASE "+phase);}
    void mouse(Minecraft mc,boolean down){mc.mouseHandler.onButton(mc.getWindow().handle(),new net.minecraft.client.input.MouseButtonInfo(1,0),down?1:0);}
    void aim(Minecraft mc,double x,double y,double z) throws Exception {
        var eye=mc.player.getEyePosition();double dx=x-eye.x,dz=z-eye.z;
        command("aim "+Math.toDegrees(Math.atan2(-dx,dz))+" "+Math.toDegrees(Math.atan2(eye.y-y,Math.hypot(dx,dz))));
    }
    void startSamples(){localActive=renderActive=localCycles=serverActive=0;lastAnimation=0;sampling=true;}
    void sample(Minecraft mc,int elapsed){
        if(elapsed<=15)return;
        float a=mc.player.getSwingAnimation(1);
        if(a>0)localActive++;
        if(a<lastAnimation-.1f)localCycles++;
        lastAnimation=a;
        var state=mc.getEntityRenderDispatcher().extractEntity(mc.player,1);
        if(state instanceof ArmedEntityRenderState armed&&armed.swingAnimation>0)renderActive++;
    }
    void assertSamples(String label){
        sampling=false;report("SAMPLES "+label+" local="+localActive+" cycles="+localCycles+" render="+renderActive+" server="+serverActive);
        check(localActive>=35&&localCycles>=5,label+" repeats local hand swings after the initial click");
        check(renderActive>=35,label+" supplies animated arm state to the real player renderer");
        check(serverActive>=35,label+" delivers punch animation to the real integrated server");
    }
    @Override public void onInitializeClient(){
        ServerTickEvents.END_SERVER_TICK.register(server->{if(sampling){var players=server.getPlayerList().getPlayers();if(!players.isEmpty()&&players.getFirst().getSwingAnimation(1)>0)serverActive++;}});
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(done||mc.player==null||mc.level==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
            try{
                if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
                var file=Path.of("../game/terrain-state.json");if(!Files.exists(file))return;
                JsonObject s;try{s=JsonParser.parseString(Files.readString(file)).getAsJsonObject();}catch(java.io.IOException|JsonParseException retry){return;}
                ++tick;int e=tick-since;
                if(e>900)throw new IllegalStateException("Timeout phase "+phase+" "+s);
                if(tick%80==0)report("STATE "+phase+" "+s+" hand="+mc.player.getMainHandItem()+" animation="+mc.player.getSwingAnimation(1));
                if(s.get("health").getAsInt()<=0)throw new IllegalStateException("Native health lost");
                if(phase==0&&tick>60&&s.get("driving").getAsBoolean()){
                    health=s.get("health").getAsInt();
                    check(s.get("scene").getAsInt()==0x52&&Math.abs(s.get("y").getAsDouble()-s.get("floor").getAsDouble())<2,"disposable Kakariko entrance starts safely on original ground");
                    check(!SkyDig.policy(mc.level).enabled(),"fresh mirror world keeps terrain mining OFF by default");
                    SkyRay.Hit hit=null;var initial=mc.player.position();
                    outer:for(double dx:new double[]{2.5,-2.5,1.5,-1.5})for(double dz:new double[]{0,1,-1}){
                        var from=initial.add(dx,2,dz);var test=SkyClip.cast(from,from.add(0,-4,0));
                        if(test!=null&&test.tri().diggable&&test.ny()>.99&&Math.abs(test.y()-initial.y)<.2){hit=test;break outer;}
                    }
                    if(hit==null)throw new IllegalStateException("No nearby original floor");
                    int[] c=SkyRay.surfaceCell(hit);cell=new BlockPos(c[0],c[1],c[2]);surfaceY=hit.y();placed=cell.above();
                    check(mc.level.getBlockState(cell).isAir(),"target is original terrain with no Minecraft block");
                    aim(mc,cell.getX()+.5,surfaceY,cell.getZ()+.5);
                    job(mc,p->{SkyDig.configure(p,true,false);p.setGameMode(GameType.SURVIVAL);p.getInventory().setSelectedSlot(8);p.getInventory().setItem(8,ItemStack.EMPTY);p.addEffect(new MobEffectInstance(MobEffects.MINING_FATIGUE,1200,2,false,false));p.inventoryMenu.broadcastFullState();});next();
                }else if(phase==1&&e>30&&SkyDig.policy(mc.level).enabled()&&mc.player.hasEffect(MobEffects.MINING_FATIGUE)){
                    mc.player.getInventory().setSelectedSlot(8);
                    check(mc.player.getMainHandItem().isEmpty(),"survival mining uses an empty punching hand");
                    check(mc.hitResult instanceof SkyClip.SoHHitResult,"real crosshair selects original Zelda terrain");
                    var c=SkyRay.surfaceCell(((SkyClip.SoHHitResult)mc.hitResult).hit);
                    check(cell.equals(new BlockPos(c[0],c[1],c[2])),"native camera aims at the intended original cell");
                    mouse(mc,true);check(mc.options.keyAttack.isDown(),"actual linked mouse handler holds attack");startSamples();next();
                }else if(phase==2){
                    sample(mc,e);
                    if(e>75){assertSamples("empty-hand terrain mining");check(SkyDigClient.preview()!=null,"sustained punching retains terrain break progress");mouse(mc,false);next();}
                }else if(phase==3&&e>20){
                    check(mc.player.getSwingAnimation(1)==0,"releasing terrain mining lets the hand return to rest");
                    job(mc,p->{check(p.getSwingAnimation(1)==0,"server punch animation also stops after release");p.getInventory().setItem(8,new ItemStack(Items.WOODEN_PICKAXE));p.inventoryMenu.broadcastFullState();});
                    mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);next();
                }else if(phase==4&&e>25&&mc.player.getMainHandItem().is(Items.WOODEN_PICKAXE)){
                    check(mc.options.getCameraType()==CameraType.THIRD_PERSON_BACK,"tool run uses the real third-person camera");
                    check(mc.hitResult instanceof SkyClip.SoHHitResult,"third-person crosshair still selects the original terrain");
                    mouse(mc,true);startSamples();next();
                }else if(phase==5){
                    sample(mc,e);
                    if(e>75){assertSamples("third-person tool terrain mining");mouse(mc,false);sampling=false;job(mc,p->p.removeEffect(MobEffects.MINING_FATIGUE));next();}
                }else if(phase==6&&e>20&&!mc.player.hasEffect(MobEffects.MINING_FATIGUE)){
                    mc.options.setCameraType(CameraType.FIRST_PERSON);mouse(mc,true);next();
                }else if(phase==7&&SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell)&&s.get("dugSections").getAsInt()>0&&s.get("cutDraws").getAsInt()>0){
                    mouse(mc,false);check(true,"held mining still completes a real native terrain cutout");
                    job(mc,p->{SkyDig.configure(p,false,false);p.level().setBlockAndUpdate(placed,Blocks.IRON_BLOCK.defaultBlockState());p.getInventory().setItem(8,ItemStack.EMPTY);p.inventoryMenu.broadcastFullState();});aim(mc,placed.getX()+.5,placed.getY()+.5,placed.getZ()+.5);next();
                }else if(phase==8&&e>30&&!SkyDig.policy(mc.level).enabled()&&mc.player.getMainHandItem().isEmpty()){
                    check(!mc.level.getBlockState(placed).isAir()&&mc.hitResult instanceof net.minecraft.world.phys.BlockHitResult&&!(mc.hitResult instanceof SkyClip.SoHHitResult),"ordinary placed Minecraft block uses vanilla crosshair/mining while terrain mining is OFF");
                    mouse(mc,true);startSamples();next();
                }else if(phase==9){
                    sample(mc,e);
                    if(e>75){assertSamples("ordinary Minecraft block mining");mouse(mc,false);next();}
                }else if(phase==10&&e>20){
                    check(mc.player.getSwingAnimation(1)==0,"ordinary mining also rests after release");
                    check(s.get("driving").getAsBoolean()&&s.get("health").getAsInt()==health,"all mining animation paths preserve Steve control and Zelda health");
                    check(!SkyDig.policy(mc.level).enabled()&&SkyDig.isDug(mc.level,SkyClient.sky().worldId,cell),"animation fix preserves the OFF setting and existing hole");
                    report("DONE actual held terrain hand/tool swings, server animation, third-person render state, release and vanilla block regression");done=true;
                }
            }catch(Throwable error){sampling=false;done=true;mouse(mc,false);report("FAIL "+error+" phase="+phase);error.printStackTrace();}
        });
    }
}
