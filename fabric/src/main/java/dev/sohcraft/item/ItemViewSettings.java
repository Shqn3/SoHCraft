package dev.sohcraft.item;

import com.google.gson.*;
import java.io.IOException;
import java.nio.file.*;
import java.util.*;

/** Local cosmetic adjustments, relative to each item's existing hand transform. */
public final class ItemViewSettings {
    public enum View {
        FIRST_PERSON("firstPerson"), THIRD_PERSON("thirdPerson"),
        FIRST_PERSON_BLOCKING("firstPersonBlocking"), THIRD_PERSON_BLOCKING("thirdPersonBlocking");
        private final String jsonName;
        View(String jsonName) { this.jsonName = jsonName; }
        public View withBlocking(boolean blocking) {
            boolean first = this == FIRST_PERSON || this == FIRST_PERSON_BLOCKING;
            return first ? (blocking ? FIRST_PERSON_BLOCKING : FIRST_PERSON) : (blocking ? THIRD_PERSON_BLOCKING : THIRD_PERSON);
        }
    }
    public record Transform(float scale, float x, float y, float z, float rotationX, float rotationY, float rotationZ) {
        public static final Transform DEFAULT = new Transform(1, 0, 0, 0, 0, 0, 0);
        public Transform(float scale, float x, float y, float z) { this(scale, x, y, z, 0, 0, 0); }
        public Transform {
            if (!Float.isFinite(scale) || scale < .1f || scale > 4
                || !offset(x) || !offset(y) || !offset(z)
                || !angle(rotationX) || !angle(rotationY) || !angle(rotationZ))
                throw new IllegalArgumentException("Size must be 0.1–4; offsets -32–32; rotation -180–180 degrees.");
        }
        private static boolean offset(float value) { return Float.isFinite(value) && Math.abs(value) <= 32; }
        private static boolean angle(float value) { return Float.isFinite(value) && Math.abs(value) <= 180; }
    }
    private final Map<String, EnumMap<View, Transform>> items = new TreeMap<>();
    public Transform get(String key, View view) {
        var value = items.get(key);
        return value == null ? Transform.DEFAULT : value.getOrDefault(view, Transform.DEFAULT);
    }
    public void set(String key, View view, Transform value) {
        Objects.requireNonNull(key); Objects.requireNonNull(view); Objects.requireNonNull(value);
        var views = items.computeIfAbsent(key, ignored -> new EnumMap<>(View.class));
        if (value.equals(Transform.DEFAULT)) views.remove(view); else views.put(view, value);
        if (views.isEmpty()) items.remove(key);
    }
    public ItemViewSettings copy() {
        ItemViewSettings copy = new ItemViewSettings(); items.forEach((key, views) -> copy.items.put(key, new EnumMap<>(views))); return copy;
    }
    /** Shipped cosmetic defaults; an existing user file remains a complete override. */
    public static ItemViewSettings bundledDefaults() {
        try (var stream = ItemViewSettings.class.getResourceAsStream("/assets/sohcraft/item-view-defaults.json")) {
            if (stream == null) throw new IOException("Missing bundled item views");
            return fromJson(new String(stream.readAllBytes(), java.nio.charset.StandardCharsets.UTF_8));
        } catch (IOException error) { throw new IllegalStateException("Could not read bundled item views", error); }
    }
    public static ItemViewSettings loadOrDefaults(Path path) throws IOException {
        return Files.exists(path) ? load(path) : bundledDefaults();
    }
    public static ItemViewSettings load(Path path) throws IOException {
        if (!Files.exists(path)) return new ItemViewSettings();
        return fromJson(Files.readString(path));
    }
    public static ItemViewSettings fromJson(String text) {
        JsonObject root = JsonParser.parseString(text).getAsJsonObject();
        if (!root.has("version") || root.get("version").getAsInt() != 1)
            throw new IllegalArgumentException("Unsupported item view settings version");
        ItemViewSettings result = new ItemViewSettings();
        JsonObject items = root.getAsJsonObject("items");
        if (items != null) for (var item : items.entrySet()) {
            JsonObject views = item.getValue().getAsJsonObject();
            for (View view : View.values()) {
                String name = view.jsonName;
                if (!views.has(name)) continue;
                JsonObject t = views.getAsJsonObject(name);
                result.set(item.getKey(), view, new Transform(number(t, "scale", 1), number(t, "x", 0), number(t, "y", 0), number(t, "z", 0),
                    number(t, "rotationX", 0), number(t, "rotationY", 0), number(t, "rotationZ", 0)));
            }
        }
        return result;
    }
    private static float number(JsonObject object, String key, float fallback) {
        return object.has(key) ? object.get(key).getAsFloat() : fallback;
    }
    public String toJson() {
        JsonObject root = new JsonObject(), values = new JsonObject(); root.addProperty("version", 1); root.add("items", values);
        items.forEach((key, views) -> {
            JsonObject value = new JsonObject(); values.add(key, value);
            for (View view : View.values()) {
                Transform t = views.getOrDefault(view, Transform.DEFAULT);
                if (t.equals(Transform.DEFAULT)) continue;
                JsonObject fields = new JsonObject(); fields.addProperty("scale", t.scale); fields.addProperty("x", t.x);
                fields.addProperty("y", t.y); fields.addProperty("z", t.z);
                fields.addProperty("rotationX", t.rotationX); fields.addProperty("rotationY", t.rotationY); fields.addProperty("rotationZ", t.rotationZ);
                value.add(view.jsonName, fields);
            }
        });
        return new GsonBuilder().setPrettyPrinting().create().toJson(root) + "\n";
    }
    public void save(Path path) throws IOException {
        Path absolute = path.toAbsolutePath(); Files.createDirectories(absolute.getParent());
        Path temporary = Files.createTempFile(absolute.getParent(), "sohcraft-item-views-", ".tmp");
        try {
            Files.writeString(temporary, toJson());
            try { Files.move(temporary, absolute, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE); }
            catch (AtomicMoveNotSupportedException ignored) { Files.move(temporary, absolute, StandardCopyOption.REPLACE_EXISTING); }
        } finally { Files.deleteIfExists(temporary); }
    }
}
