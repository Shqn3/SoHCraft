package dev.sohcraft.item;

import com.google.gson.*;
import java.io.IOException;
import java.nio.file.*;

/** One Minecraft player's inventories in one mirror world. Invalid files are never replaced. */
public final class InventoryProfileStore {
    private final JsonObject root;
    public InventoryProfileStore() {
        root=new JsonObject(); root.addProperty("version",1); root.add("profiles",new JsonObject());
    }
    private InventoryProfileStore(JsonObject root) { this.root=root; }
    public InventoryProfileStore copy() { return new InventoryProfileStore(root.deepCopy()); }
    public boolean isEmpty() { return root.getAsJsonObject("profiles").isEmpty(); }
    public JsonObject get(String key) {
        var value=root.getAsJsonObject("profiles").get(key); return value==null?null:value.getAsJsonObject().deepCopy();
    }
    public void put(String key,JsonObject value) {
        if(!key.matches("[0-9a-f]{32}"))throw new IllegalArgumentException("Invalid save profile key");
        root.getAsJsonObject("profiles").add(key,value.deepCopy());
    }
    public void activate(String key) { root.addProperty("active",key); }
    public static InventoryProfileStore load(Path path) throws IOException {
        if(!Files.exists(path))return new InventoryProfileStore();
        try {
            if(Files.size(path)>16*1024*1024)throw new IOException("Inventory profiles file is too large");
            var root=JsonParser.parseString(Files.readString(path)).getAsJsonObject();
            if(root.get("version").getAsInt()!=1 || !root.get("profiles").isJsonObject())throw new IllegalArgumentException("Unknown inventory profiles schema");
            for(var entry:root.getAsJsonObject("profiles").entrySet())
                if(!entry.getKey().matches("[0-9a-f]{32}") || !entry.getValue().isJsonObject())throw new IllegalArgumentException("Invalid inventory profile");
            return new InventoryProfileStore(root);
        } catch(RuntimeException error) { throw new IOException("Could not read inventory profiles; original file preserved",error); }
    }
    public void save(Path path) throws IOException {
        Path target=path.toAbsolutePath();Files.createDirectories(target.getParent());
        Path temporary=Files.createTempFile(target.getParent(),"sohcraft-inventories-",".tmp");
        try {
            Files.writeString(temporary,new GsonBuilder().setPrettyPrinting().create().toJson(root)+"\n");
            try {Files.move(temporary,target,StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.ATOMIC_MOVE);}
            catch(AtomicMoveNotSupportedException ignored){Files.move(temporary,target,StandardCopyOption.REPLACE_EXISTING);}
        } finally {Files.deleteIfExists(temporary);}
    }
}
