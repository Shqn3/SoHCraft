package dev.sohcraft.tests;
import com.google.gson.*;
import dev.sohcraft.client.*;
import dev.sohcraft.item.ZeldaItem;
import dev.sohcraft.world.SkyClip;
import java.nio.file.*;
import java.util.concurrent.CompletableFuture;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.Identifier;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.level.GameType;
import net.minecraft.world.phys.BlockHitResult;
public class EffectsProbe implements ClientModInitializer {
    volatile String serverState="{}";String result="";CompletableFuture<Void> job;
    static JsonArray mobs(Iterable<? extends net.minecraft.world.entity.Entity> entities) {
        var out=new JsonArray();for(var a:entities)if(a instanceof LivingEntity && !(a instanceof net.minecraft.world.entity.player.Player) && !(a instanceof dev.sohcraft.combat.SoHActorEntity)) {
            var e=new JsonObject();e.addProperty("type",BuiltInRegistries.ENTITY_TYPE.getKey(a.getType()).toString());e.addProperty("x",a.getX());e.addProperty("y",a.getY());e.addProperty("z",a.getZ());e.addProperty("health",((LivingEntity)a).getHealth());out.add(e);
        }return out;
    }
    void server(Minecraft mc,java.util.function.Consumer<ServerPlayer> action){job=mc.getSingleplayerServer().submit(()->{action.accept(mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID()));return null;});}
    public void onInitializeClient() {
        ServerTickEvents.END_SERVER_TICK.register(s->{var state=new JsonObject();var p=s.getPlayerList().getPlayers();if(!p.isEmpty()){state.add("mobs",mobs(p.getFirst().level().getAllEntities()));state.addProperty("difficulty",p.getFirst().level().getDifficulty().toString());state.addProperty("health",p.getFirst().getHealth());}serverState=state.toString();});
        ClientTickEvents.END_CLIENT_TICK.register(mc->{if(mc.player==null||mc.level==null||mc.getSingleplayerServer()==null)return;
            try {
                if(job!=null&&job.isDone()){job.join();job=null;}
                var command=Path.of("effects-client-command.json");
                if(job==null&&Files.exists(command)) {
                    var c=JsonParser.parseString(Files.readString(command)).getAsJsonObject();Files.delete(command);var op=c.get("op").getAsString();
                    if(op.equals("egg")) {var item=BuiltInRegistries.ITEM.getValue(Identifier.parse(c.get("item").getAsString()));server(mc,p->{p.setGameMode(GameType.CREATIVE);p.getInventory().setItem(8,new ItemStack(item,10));p.getInventory().setSelectedSlot(8);p.inventoryMenu.broadcastFullState();});mc.player.getInventory().setSelectedSlot(8);}
                    if(op.equals("select")){int id=c.get("id").getAsInt();server(mc,p->{for(int i=0;i<9;i++)if(p.getInventory().getItem(i).getItem() instanceof ZeldaItem item&&item.definition.id()==id){p.getInventory().setSelectedSlot(i);p.inventoryMenu.broadcastFullState();}});for(int i=0;i<9;i++)if(mc.player.getInventory().getItem(i).getItem() instanceof ZeldaItem item&&item.definition.id()==id)mc.player.getInventory().setSelectedSlot(i);}
                    if(op.equals("use")) {result=mc.hitResult instanceof BlockHitResult hit?mc.gameMode.useItemOn(mc.player,InteractionHand.MAIN_HAND,hit).toString():"no block hit";}
                    if(op.equals("spin"))SpinInput.key.setDown(c.get("down").getAsBoolean());
                    if(op.equals("survival"))server(mc,p->p.setGameMode(GameType.SURVIVAL));
                    if(op.equals("sink"))mc.options.keyShift.setDown(c.get("down").getAsBoolean());
                    if(op.equals("pool") || op.equals("unpool"))server(mc,p->{for(int x=-2;x<=1;x++)for(int z=13;z<=16;z++)for(int y=10;y<=12;y++)p.level().setBlockAndUpdate(new net.minecraft.core.BlockPos(x,y,z),(op.equals("unpool")?net.minecraft.world.level.block.Blocks.AIR:y==10?net.minecraft.world.level.block.Blocks.STONE:net.minecraft.world.level.block.Blocks.WATER).defaultBlockState());});
                    if(op.equals("clear"))server(mc,p->{for(var a:p.level().getAllEntities())if(a instanceof LivingEntity && !(a instanceof net.minecraft.world.entity.player.Player) && !(a instanceof dev.sohcraft.combat.SoHActorEntity))a.discard();});
                    if(op.equals("summon"))server(mc,p->p.level().getServer().getCommands().performPrefixedCommand(p.level().getServer().createCommandSourceStack(),"summon minecraft:zombie "+p.getX()+" "+p.getY()+" "+(p.getZ()+2)+" {PersistenceRequired:1b}"));
                }
                var state=new JsonObject();var p=mc.player;state.addProperty("linked",SkyClient.linked());state.addProperty("x",p.getX());state.addProperty("y",p.getY());state.addProperty("z",p.getZ());state.addProperty("yaw",p.getYRot());state.addProperty("pitch",p.getXRot());state.addProperty("eye",p.getEyeY());state.addProperty("ground",p.onGround());state.addProperty("water",p.isInWater());state.addProperty("hand",p.getMainHandItem().toString());state.addProperty("result",result);state.addProperty("health",p.getHealth());state.addProperty("nativeHit",mc.hitResult instanceof SkyClip.SoHHitResult);state.addProperty("hit",String.valueOf(mc.hitResult));state.add("mobs",mobs(mc.level.entitiesForRendering()));state.add("server",JsonParser.parseString(serverState));
                if(mc.hitResult instanceof BlockHitResult hit){var pos=hit.getLocation();var a=new JsonArray();a.add(pos.x);a.add(pos.y);a.add(pos.z);state.add("target",a);state.addProperty("targetAir",mc.level.getBlockState(hit.getBlockPos()).isAir());}
                Files.writeString(Path.of("effects-client-state.tmp"),state.toString());Files.move(Path.of("effects-client-state.tmp"),Path.of("effects-client-state.json"),StandardCopyOption.REPLACE_EXISTING);
            } catch(Throwable e){try{Files.writeString(Path.of("effects-client-errors.log"),e.toString()+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception ignored){ }e.printStackTrace();}
        });
    }
}
