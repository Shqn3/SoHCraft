package dev.sohcraft.config;

import com.google.gson.*;
import java.io.IOException;
import java.nio.file.*;

/** Local gameplay preferences. Missing settings retain original OoT behavior. */
public final class GameplaySettings {
    private final JsonObject values;
    public GameplaySettings() {
        values = new JsonObject(); values.addProperty("version", 1);
    }
    private GameplaySettings(JsonObject values) { this.values = values; }
    public boolean marketReDeadFreeze() {
        return values.has("marketReDeadFreeze") && values.get("marketReDeadFreeze").getAsBoolean();
    }
    public GameplaySettings withMarketReDeadFreeze(boolean enabled) {
        var copy = values.deepCopy(); copy.addProperty("marketReDeadFreeze", enabled);
        return new GameplaySettings(copy);
    }
    public static GameplaySettings load(Path path) throws IOException {
        return Files.exists(path) ? fromJson(Files.readString(path)) : new GameplaySettings();
    }
    public static GameplaySettings fromJson(String text) {
        JsonObject root = JsonParser.parseString(text).getAsJsonObject();
        if (!root.has("version") || !root.get("version").equals(new JsonPrimitive(1)))
            throw new IllegalArgumentException("Unsupported gameplay settings version");
        if (root.has("marketReDeadFreeze") && (!root.get("marketReDeadFreeze").isJsonPrimitive()
            || !root.getAsJsonPrimitive("marketReDeadFreeze").isBoolean()))
            throw new IllegalArgumentException("Castle Town ReDead freezing must be true or false");
        return new GameplaySettings(root);
    }
    public String toJson() {
        return new GsonBuilder().setPrettyPrinting().create().toJson(values) + "\n";
    }
    public void save(Path path) throws IOException {
        Path target = path.toAbsolutePath(); Files.createDirectories(target.getParent());
        Path temporary = Files.createTempFile(target.getParent(), "sohcraft-gameplay-", ".tmp");
        try {
            Files.writeString(temporary, toJson());
            try { Files.move(temporary, target, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE); }
            catch (AtomicMoveNotSupportedException ignored) { Files.move(temporary, target, StandardCopyOption.REPLACE_EXISTING); }
        } finally { Files.deleteIfExists(temporary); }
    }
}
