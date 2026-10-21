package dev.sohcraft.client;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.config.GameplaySettings;
import java.io.IOException;
import java.nio.file.*;
import net.fabricmc.loader.api.FabricLoader;

public final class GameplayConfig {
    public static final Path PATH = FabricLoader.getInstance().getConfigDir().resolve("sohcraft-gameplay.json");
    private static volatile GameplaySettings current = new GameplaySettings();
    private static boolean preserveInvalid;
    public static String loadWarning = "";
    public static void load() {
        current = new GameplaySettings(); preserveInvalid = false; loadWarning = "";
        try { current = GameplaySettings.load(PATH); }
        catch (Exception error) {
            preserveInvalid = true;
            loadWarning = "Settings could not load. Saving will keep a backup.";
            SoHCraft.LOG.warn("Could not load SoHCraft gameplay settings: {}", PATH, error);
        }
    }
    public static boolean marketReDeadFreeze() { return current.marketReDeadFreeze(); }
    public static void setMarketReDeadFreeze(boolean enabled) throws IOException {
        if (preserveInvalid && Files.exists(PATH)) {
            Files.copy(PATH, PATH.resolveSibling(PATH.getFileName() + ".invalid-" + System.currentTimeMillis() + ".bak"));
            preserveInvalid = false;
        }
        GameplaySettings next = current.withMarketReDeadFreeze(enabled);
        next.save(PATH); current = next; loadWarning = "";
    }
}
