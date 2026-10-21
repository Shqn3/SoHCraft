package dev.sohcraft.tests;

import dev.sohcraft.client.SkyClient;
import dev.sohcraft.item.InventorySnapshot;
import java.nio.file.*;
import java.util.concurrent.*;
import com.google.gson.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.minecraft.core.*;
import net.minecraft.core.component.DataComponents;
import net.minecraft.network.chat.Component;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.item.*;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.phys.*;

/** Real integrated server, actual Save_LoadFile commands and vanilla survival mining. Private fixture only. */
public final class MiningInventoryProbe implements ClientModInitializer {
    private final boolean resume=Boolean.getBoolean("sohcraft.inventoryResume");
    private int tick,phase,since,lastStage=-1,queued=-1;private String a,b,c;private boolean done,mining;private BlockPos block;
    private CompletableFuture<Void> pending;
    private static synchronized void report(String value){try{Files.writeString(Path.of("mining-inventory-client.log"),value+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    private static void check(boolean value,String message){if(!value)throw new IllegalStateException(message);report("PASS "+message);}
    private static int count(ServerPlayer p,Item item){int count=0;for(int i=0;i<p.getInventory().getContainerSize();i++)if(p.getInventory().getItem(i).is(item))count+=p.getInventory().getItem(i).getCount();return count;}
    private static void seed(ServerPlayer p){
        p.getInventory().setItem(12,new ItemStack(Items.DIAMOND,13));
        var pick=new ItemStack(Items.NETHERITE_PICKAXE);pick.setDamageValue(5);pick.set(DataComponents.CUSTOM_NAME,Component.literal("Save A keepsake"));p.getInventory().setItem(13,pick);
        var hat=new ItemStack(Items.DIAMOND_HELMET);hat.setDamageValue(7);p.setItemSlot(net.minecraft.world.entity.EquipmentSlot.HEAD,hat);
        p.setItemSlot(net.minecraft.world.entity.EquipmentSlot.OFFHAND,new ItemStack(Items.TOTEM_OF_UNDYING));
        p.getEnderChestInventory().setItem(4,new ItemStack(Items.EMERALD,5));p.getInventory().setSelectedSlot(4);
        p.experienceLevel=5;p.totalExperience=67;p.experienceProgress=0.25f;
    }
    private static void checkA(ServerPlayer p){
        check(count(p,Items.DIAMOND)==13,"save A diamond count retained");
        var pick=p.getInventory().getItem(13);check(pick.is(Items.NETHERITE_PICKAXE)&&pick.getDamageValue()==5&&pick.getHoverName().getString().equals("Save A keepsake"),"save A custom item components and damage retained");
        check(p.getItemBySlot(net.minecraft.world.entity.EquipmentSlot.HEAD).is(Items.DIAMOND_HELMET)&&p.getItemBySlot(net.minecraft.world.entity.EquipmentSlot.HEAD).getDamageValue()==7,"save A armor retained");
        check(p.getOffhandItem().is(Items.TOTEM_OF_UNDYING),"save A ordinary offhand retained");
        check(p.getEnderChestInventory().getItem(4).is(Items.EMERALD)&&p.getEnderChestInventory().getItem(4).getCount()==5,"save A ender chest retained");
        check(p.experienceLevel==5&&p.totalExperience==67&&Math.abs(p.experienceProgress-0.25f)<0.0001,"save A experience retained");
    }
    private void job(net.minecraft.client.Minecraft mc,java.util.function.Consumer<ServerPlayer> work){
        var id=mc.player.getUUID();pending=new CompletableFuture<>();mc.getSingleplayerServer().execute(()->{try{work.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(id));pending.complete(null);}catch(Throwable e){pending.completeExceptionally(e);}});
    }
    private void command(int slot){queued=slot;}
    private void dispatchCommand(int slot){try{Files.writeString(Path.of("../game/save-command.txt"),Integer.toString(slot));}catch(Exception e){throw new RuntimeException(e);}since=tick;}
    private static int crackVertices() throws Exception {
        var type=Class.forName("dev.sohcraft.client.render.AvatarExporter");var field=type.getDeclaredField("SCENE");field.setAccessible(true);var scene=field.get(null);field=type.getDeclaredField("batches");field.setAccessible(true);int count=0;for(var batch:((java.util.Map<?,?>)field.get(scene)).values()){var flags=batch.getClass().getDeclaredField("flags");flags.setAccessible(true);if((flags.getInt(batch)&256)!=0){var size=batch.getClass().getDeclaredField("count");size.setAccessible(true);count+=size.getInt(batch);}}return count;
    }
    private void next(){phase++;since=tick;}
    public void onInitializeClient(){
        ServerPlayConnectionEvents.JOIN.register((handler,sender,server)->{if(!resume)seed(handler.getPlayer());});
        ClientTickEvents.START_CLIENT_TICK.register(mc->{if(mining&&mc.player!=null){mc.hitResult=new BlockHitResult(Vec3.atCenterOf(block),Direction.UP,block,false);mc.options.keyAttack.setDown(true);}});
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(done||mc.player==null||mc.getSingleplayerServer()==null||!SkyClient.linked())return;
            try {
                if(pending!=null){if(!pending.isDone())return;pending.join();pending=null;}
                if(queued>=0){int slot=queued;queued=-1;dispatchCommand(slot);return;}
                var state=InventorySnapshot.read();if(state==null||!state.validProfileKey()||SkyClient.sky().loading())return;
                if(tick>30 && (mc.player.getHealth()<=0||mc.player.getY()<-1))throw new IllegalStateException("Unsafe test floor/health");
                ++tick;
                if(tick>1900)throw new IllegalStateException("Live test timeout phase "+phase);
                String key=state.profileKey();
                if(resume){
                    if(phase==0&&tick>40){c=key;job(mc,p->check(count(p,Items.COPPER_INGOT)==4&&count(p,Items.DIAMOND)==0&&count(p,Items.GOLD_INGOT)==0,"replacement save C restored across process restart"));command(1);next();}
                    else if(phase==1&&!key.equals(c)&&tick-since>25){b=key;job(mc,p->check(count(p,Items.GOLD_INGOT)==7&&count(p,Items.COPPER_INGOT)==0,"save B independently restored across process restart"));command(0);next();}
                    else if(phase==2&&key.equals(c)&&tick-since>25){job(mc,p->check(count(p,Items.COPPER_INGOT)==4,"save C restored again after restart and B switch"));next();}
                    else if(phase==3){done=true;report("DONE restart inventory test");mc.stop();}
                    return;
                }
                if(phase==0&&tick>40){a=key;job(mc,MiningInventoryProbe::checkA);report("KEY A="+a);command(1);next();}
                else if(phase==1&&!key.equals(a)&&tick-since>25){b=key;report("KEY B="+b);job(mc,p->{check(count(p,Items.DIAMOND)==0&&count(p,Items.NETHERITE_PICKAXE)==0,"new native save B has no save A items");check(p.getEnderChestInventory().isEmpty(),"new native save B has a fresh ender chest");p.getInventory().setItem(12,new ItemStack(Items.GOLD_INGOT,7));});command(0);next();}
                else if(phase==2&&key.equals(a)&&tick-since>25){job(mc,p->{checkA(p);check(count(p,Items.GOLD_INGOT)==0,"save B items never leak back into A");});command(1);next();}
                else if(phase==3&&key.equals(b)&&tick-since>25){job(mc,p->check(count(p,Items.GOLD_INGOT)==7&&count(p,Items.DIAMOND)==0,"save B inventory restores on second visit"));command(0);next();}
                else if(phase==4&&key.equals(a)&&tick-since>25){
                    block=mc.player.blockPosition().offset(1,1,0);
                    job(mc,p->{p.getInventory().setItem(8,new ItemStack(Items.WOODEN_AXE));p.getInventory().setSelectedSlot(8);p.level().setBlock(block,Blocks.IRON_BLOCK.defaultBlockState(),3);p.getInventory().setChanged();p.inventoryMenu.broadcastFullState();});next();
                }
                else if(phase==5&&tick-since>30&&!mc.level.getBlockState(block).isAir()){
                    mc.player.getInventory().setSelectedSlot(8);mc.player.getInventory().setItem(8,new ItemStack(Items.WOODEN_AXE));
                    mc.gameMode.startDestroyBlock(block,Direction.UP);mining=true;next();report("START genuine vanilla survival mining at "+block);
                }
                else if(phase==6){
                    boolean result=mc.gameMode.continueDestroyBlock(block,Direction.UP);if(tick-since<4)report("MINING trace continue="+result+" destroying="+mc.gameMode.isDestroying()+" hand="+mc.player.getMainHandItem());
                    var progress=((dev.sohcraft.client.mixin.ClientLevelAccessor)mc.level).sohcraft$destroyingBlocks();
                    int stage=-1;for(var entry:progress.values())if(entry.getPos().equals(block))stage=Math.max(stage,entry.getProgress());
                    if(stage>lastStage){report("PASS vanilla mining stage "+stage);lastStage=stage;}
                    if(lastStage>=7){mining=false;mc.options.keyAttack.setDown(false);mc.gameMode.stopDestroyBlock();mc.getConnection().send(new net.minecraft.network.protocol.game.ServerboundPlayerActionPacket(net.minecraft.network.protocol.game.ServerboundPlayerActionPacket.Action.ABORT_DESTROY_BLOCK,block,Direction.UP));next();}
                    if(tick-since>700)throw new IllegalStateException("Vanilla mining did not advance: "+lastStage);
                }
                else if(phase==7&&tick-since>25){
                    var progress=((dev.sohcraft.client.mixin.ClientLevelAccessor)mc.level).sohcraft$destroyingBlocks();
                    check(crackVertices()==0,"releasing mining removes captured crack triangles immediately");
                    job(mc,p->{p.getInventory().setItem(8,new ItemStack(Items.DIAMOND_PICKAXE));p.getInventory().setSelectedSlot(8);p.inventoryMenu.broadcastFullState();});phase=13;since=tick;
                }
                else if(phase==13&&tick-since>15){job(mc,p->check(p.gameMode.destroyBlock(block),"survival ServerPlayerGameMode completes normal block breaking"));phase=14;since=tick;}
                else if(phase==14&&tick-since>20){check(mc.level.getBlockState(block).isAir(),"completed break removes the block on the actual client");check(crackVertices()==0,"completed break leaves no crack triangles");phase=8;since=tick;}
                else if(phase==8&&tick-since>20){
                    var file=Path.of("../game/Save/file1.sav");var value=JsonParser.parseString(Files.readString(file)).getAsJsonObject();
                    value.getAsJsonObject("sections").getAsJsonObject("sohStats").getAsJsonObject("data").addProperty("fileCreatedAt",1791247628285L);
                    Files.writeString(file,new Gson().toJson(value));command(0);next();
                }
                else if(phase==9&&!key.equals(a)&&tick-since>25){c=key;check(!c.equals(b),"replacement native save in the same slot gets a distinct durable key");job(mc,p->{check(count(p,Items.DIAMOND)==0&&count(p,Items.GOLD_INGOT)==0,"replacement save C gets fresh inventory");p.getInventory().setItem(12,new ItemStack(Items.COPPER_INGOT,4));});command(1);next();}
                else if(phase==10&&key.equals(b)&&tick-since>25){job(mc,p->check(count(p,Items.GOLD_INGOT)==7&&count(p,Items.COPPER_INGOT)==0,"replacing save A preserves save B bag"));command(0);next();}
                else if(phase==11&&key.equals(c)&&tick-since>25){job(mc,p->check(count(p,Items.COPPER_INGOT)==4,"replacement save C bag restores independently"));next();}
                else if(phase==12){report("DONE mining and native inventory test");done=true;mc.stop();}
            }catch(Throwable error){mining=false;mc.options.keyAttack.setDown(false);report("FAIL "+error+" cause="+error.getCause()+" phase="+phase+"; DONE");done=true;}
        });
    }
}
