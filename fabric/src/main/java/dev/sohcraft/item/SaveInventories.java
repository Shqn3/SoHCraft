package dev.sohcraft.item;

import com.google.gson.*;
import com.mojang.serialization.JsonOps;
import dev.sohcraft.SoHCraft;
import java.io.IOException;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerLifecycleEvents;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.minecraft.resources.RegistryOps;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.level.storage.LevelResource;

/** Server-thread switching, so host and authenticated guests use the same inventory rules. */
public final class SaveInventories {
    private static final class Session {
        InventoryProfileStore store; final Path path; String key; int saved,warning;
        Session(Path path) throws IOException {this.path=path;store=InventoryProfileStore.load(path);}
    }
    private static final Map<UUID,Session> sessions=new HashMap<>();
    private static final Map<UUID,Integer> warnings=new HashMap<>();
    public static void init() {
        ServerPlayConnectionEvents.DISCONNECT.register((handler,server)->flush(handler.getPlayer(),true));
        ServerLifecycleEvents.SERVER_STOPPING.register(server->{for(var player:server.getPlayerList().getPlayers())flush(player,false);});
        ServerLifecycleEvents.SERVER_STOPPED.register(server->{sessions.clear();warnings.clear();});
    }
    private static JsonElement encode(ServerPlayer p,ItemStack stack) throws IOException {
        var result=ItemStack.CODEC.encodeStart(RegistryOps.create(JsonOps.INSTANCE,p.registryAccess()),stack);
        if(result.error().isPresent())throw new IOException(result.error().get().message());
        return result.result().orElseThrow();
    }
    private static ItemStack decode(ServerPlayer p,JsonElement data) throws IOException {
        var result=ItemStack.CODEC.parse(RegistryOps.create(JsonOps.INSTANCE,p.registryAccess()),data);
        if(result.error().isPresent())throw new IOException(result.error().get().message());
        return result.result().orElseThrow();
    }
    private static JsonArray capture(ServerPlayer p,net.minecraft.world.Container inventory) throws IOException {
        var items=new JsonArray();
        for(int i=0;i<inventory.getContainerSize();i++)if(!inventory.getItem(i).isEmpty()) {
            var item=new JsonObject();item.addProperty("slot",i);item.add("stack",encode(p,inventory.getItem(i)));items.add(item);
        }
        return items;
    }
    private static JsonObject capture(ServerPlayer p) throws IOException {
        var value=new JsonObject();value.add("items",capture(p,p.getInventory()));value.add("enderChest",capture(p,p.getEnderChestInventory()));
        value.addProperty("selected",p.getInventory().getSelectedSlot());value.addProperty("level",p.experienceLevel);
        value.addProperty("experience",p.totalExperience);value.addProperty("progress",p.experienceProgress);
        if(!p.inventoryMenu.getCarried().isEmpty())value.add("carried",encode(p,p.inventoryMenu.getCarried()));
        return value;
    }
    private static ItemStack[] items(ServerPlayer p,JsonArray source,int size) throws IOException {
        var result=new ItemStack[size];Arrays.fill(result,ItemStack.EMPTY);
        if(source!=null)for(var entry:source) {
            var item=entry.getAsJsonObject();int slot=item.get("slot").getAsInt();
            if(slot<0 || slot>=size || !result[slot].isEmpty())throw new IOException("Invalid saved inventory slot");
            result[slot]=decode(p,item.get("stack"));
        }
        return result;
    }
    private record Prepared(ItemStack[] items,ItemStack[] ender,ItemStack carried,int selected,int level,int experience,float progress,boolean fresh) {}
    private static Prepared prepare(ServerPlayer p,JsonObject value) throws IOException {
        boolean fresh=value.has("fresh")&&value.get("fresh").getAsBoolean();
        var inventory=items(p,value.getAsJsonArray("items"),p.getInventory().getContainerSize());
        var ender=items(p,value.getAsJsonArray("enderChest"),p.getEnderChestInventory().getContainerSize());
        int selected=fresh?0:value.get("selected").getAsInt(),level=fresh?0:value.get("level").getAsInt(),experience=fresh?0:value.get("experience").getAsInt();
        float progress=fresh?0:value.get("progress").getAsFloat();
        if(selected<0||selected>=9||level<0||experience<0||!Float.isFinite(progress)||progress<0||progress>1)throw new IOException("Invalid saved inventory state");
        return new Prepared(inventory,ender,value.has("carried")?decode(p,value.get("carried")):ItemStack.EMPTY,selected,level,experience,progress,fresh);
    }
    private static void apply(ServerPlayer p,Prepared value) {
        p.stopUsingItem();
        for(int i=0;i<value.items.length;i++)p.getInventory().setItem(i,value.items[i]);
        for(int i=0;i<value.ender.length;i++)p.getEnderChestInventory().setItem(i,value.ender[i]);
        p.inventoryMenu.setCarried(value.carried);p.getInventory().setSelectedSlot(value.selected);
        p.experienceLevel=value.level;p.totalExperience=value.experience;p.experienceProgress=value.progress;
        p.getInventory().setChanged();p.inventoryMenu.broadcastFullState();
        p.connection.send(new net.minecraft.network.protocol.game.ClientboundSetExperiencePacket(p.experienceProgress,p.totalExperience,p.experienceLevel));
        p.connection.send(new net.minecraft.network.protocol.game.ClientboundSetHeldSlotPacket(p.getInventory().getSelectedSlot()));
    }
    /** False means a failed save/restore left the outgoing inventory intact; don't mirror the new loadout yet. */
    public static boolean tick(ServerPlayer p,InventorySnapshot state) {
        if(!p.level().getServer().getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME))return true;
        Session session=sessions.get(p.getUUID());int now=p.level().getServer().getTickCount();
        try {
            if(state==null||!state.validProfileKey())return true;
            if(session==null) {
                var path=p.level().getServer().getWorldPath(LevelResource.ROOT).resolve("data/sohcraft-inventories").resolve(p.getUUID()+".json");
                session=new Session(path);sessions.put(p.getUUID(),session);
            }
            String key=state.profileKey();
            if(!key.equals(session.key)) {
                // Return container/crafting cursor items before taking the outgoing snapshot.
                p.closeContainer();
                var next=session.store.copy();
                if(session.key!=null)next.put(session.key,capture(p));
                JsonObject incoming=next.get(key);boolean adopt=next.isEmpty();
                if(incoming==null) {
                    incoming=adopt?capture(p):new JsonObject();if(!adopt)incoming.addProperty("fresh",true);
                    next.put(key,incoming);
                }
                Prepared prepared=prepare(p,incoming); // Validate every stack before touching the inventory.
                next.activate(key);next.save(session.path); // The outgoing inventory is durable before applying another.
                session.store=next;session.key=key;
                if(!adopt)apply(p,prepared);
                session.store.put(key,capture(p));session.store.save(session.path);session.saved=now;
                SoHCraft.LOG.info("SoHCraft: selected Zelda save inventory {} for {}",key,p.getPlainTextName());
            } else if(now-session.saved>=100)save(p,session,now);
            return true;
        } catch(Exception error) {
            if(!warnings.containsKey(p.getUUID())||now-warnings.get(p.getUUID())>=100) {
                warnings.put(p.getUUID(),now);
                if(session!=null)session.warning=now;
                SoHCraft.LOG.error("SoHCraft: inventory profile could not save/restore; existing data retained",error);
                p.sendSystemMessage(net.minecraft.network.chat.Component.literal("SoHCraft could not save or restore this save's Minecraft inventory. Existing data was kept; check the Minecraft log."));
            }
            return false;
        }
    }
    private static void save(ServerPlayer p,Session session,int now) throws IOException {
        if(session.key==null)return;
        var next=session.store.copy();next.put(session.key,capture(p));next.save(session.path);session.store=next;session.saved=now;
    }
    private static void flush(ServerPlayer p,boolean remove) {
        var session=sessions.get(p.getUUID());
        if(session!=null)try{save(p,session,p.level().getServer().getTickCount());}
        catch(Exception error){SoHCraft.LOG.error("Could not save Zelda-specific Minecraft inventory",error);}
        if(remove)sessions.remove(p.getUUID());
    }
}
