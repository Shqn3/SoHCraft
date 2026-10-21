package dev.sohcraft.client.item;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.item.ItemViewSettings;
import java.io.IOException;
import java.nio.file.*;
import net.fabricmc.loader.api.FabricLoader;

public final class ItemViewConfig {
    public static final Path PATH = FabricLoader.getInstance().getConfigDir().resolve("sohcraft-item-views.json");
    private static volatile ItemViewSettings current = ItemViewSettings.bundledDefaults();
    private static boolean preserveInvalid;
    public static String loadWarning = "";
    public static void load() {
        current = ItemViewSettings.bundledDefaults(); preserveInvalid = false; loadWarning = "";
        try { current = ItemViewSettings.loadOrDefaults(PATH); }
        catch (Exception error) {
            preserveInvalid = true;
            loadWarning = "Could not load settings; original file will be backed up when you save.";
            SoHCraft.LOG.warn("SoHCraft item view settings could not be loaded: {}", PATH, error);
        }
    }
    public static ItemViewSettings snapshot() { return current.copy(); }
    public static ItemViewSettings.Transform get(String key, ItemViewSettings.View view) { return current.get(key, view); }
    public static void save(ItemViewSettings settings) throws IOException {
        if (preserveInvalid && Files.exists(PATH)) {
            Files.copy(PATH, PATH.resolveSibling(PATH.getFileName() + ".invalid-" + System.currentTimeMillis() + ".bak"));
            preserveInvalid = false;
        }
        settings.save(PATH); current = settings.copy(); loadWarning = "";
    }
}
