package dev.sohcraft.net;

import dev.sohcraft.item.InventorySnapshot;
import dev.sohcraft.link.SkyLink;
import java.util.List;
import net.minecraft.network.RegistryFriendlyByteBuf;

/** Public gameplay data only. Asset paths, saves and account data never go over the network. */
public record NativeState(InventorySnapshot inventory, SkyLink.SkyState sky, List<SkyLink.Actor> actors) {
    public static final int NETWORK_VERSION = 2;
    public static final int MAX_ACTORS = 512;
    public static NativeState read() {
        var inventory = InventorySnapshot.read();
        var sky = new SkyLink.SkyState();
        if (inventory == null || !SkyLink.readSkyState(sky)) return null;
        var actors = new java.util.ArrayList<SkyLink.Actor>();
        SkyLink.readActors(actors);
        return new NativeState(inventory, sky, List.copyOf(actors.subList(0, Math.min(MAX_ACTORS, actors.size()))));
    }
    public boolean valid() {
        if (inventory == null || inventory.session() == 0 || inventory.age() < 0 || inventory.age() > 1
            || sky.healthSession == 0 || sky.healthRevision == 0 || !sky.inGame()
            || !Float.isFinite(sky.health) || !Float.isFinite(sky.maxHealth)
            || sky.maxHealth < 1 || sky.maxHealth > 1024 || sky.health < 0 || sky.health > sky.maxHealth
            || !Double.isFinite(sky.healthDeltaBaseline) || Math.abs(sky.healthDeltaBaseline) > 1.0E9
            || actors.size() > MAX_ACTORS) return false;
        return actors.stream().allMatch(a -> Float.isFinite(a.x()) && Float.isFinite(a.y()) && Float.isFinite(a.z())
            && Math.abs(a.x()) < 3.0E7 && Math.abs(a.y()) < 3.0E7 && Math.abs(a.z()) < 3.0E7
            && Float.isFinite(a.yaw()) && Float.isFinite(a.width()) && Float.isFinite(a.height())
            && a.width() > 0 && a.width() < 256 && a.height() > 0 && a.height() < 256);
    }
    public void write(RegistryFriendlyByteBuf b) {
        b.writeVarInt(NETWORK_VERSION);
        b.writeByteArray(inventory.networkBytes());
        b.writeInt(sky.flags); b.writeInt(sky.worldId); b.writeInt(sky.collisionEpoch);
        b.writeFloat(sky.health); b.writeFloat(sky.maxHealth);
        b.writeInt(sky.healthSession); b.writeInt(sky.healthRevision); b.writeDouble(sky.healthDeltaBaseline);
        b.writeVarInt(actors.size());
        for (var a : actors) {
            b.writeInt(a.formId()); b.writeInt(a.flags()); b.writeFloat(a.x()); b.writeFloat(a.y()); b.writeFloat(a.z());
            b.writeFloat(a.yaw()); b.writeFloat(a.width()); b.writeFloat(a.height());
            b.writeFloat(a.healthFrac()); b.writeInt(a.level()); b.writeUtf(a.name(), 64);
        }
    }
    public static NativeState read(RegistryFriendlyByteBuf b) {
        if (b.readVarInt() != NETWORK_VERSION) throw new IllegalArgumentException("Different SoHCraft multiplayer version");
        var inventory = InventorySnapshot.decode(b.readByteArray(dev.sohcraft.link.Proto.INVENTORY_BYTES));
        var sky = new SkyLink.SkyState();
        sky.flags=b.readInt(); sky.worldId=b.readInt(); sky.collisionEpoch=b.readInt();
        sky.health=b.readFloat(); sky.maxHealth=b.readFloat();
        sky.healthSession=b.readInt(); sky.healthRevision=b.readInt(); sky.healthDeltaBaseline=b.readDouble();
        int count=b.readVarInt();
        if(count<0 || count>MAX_ACTORS) throw new IllegalArgumentException("actor count");
        var actors=new java.util.ArrayList<SkyLink.Actor>(count);
        for(int i=0;i<count;i++) actors.add(new SkyLink.Actor(b.readInt(),b.readInt(),b.readFloat(),b.readFloat(),b.readFloat(),
            b.readFloat(),b.readFloat(),b.readFloat(),b.readFloat(),b.readInt(),b.readUtf(64)));
        return new NativeState(inventory,sky,List.copyOf(actors));
    }
}
