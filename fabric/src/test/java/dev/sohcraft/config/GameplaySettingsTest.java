package dev.sohcraft.config;

import static org.junit.jupiter.api.Assertions.*;
import java.nio.file.*;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

class GameplaySettingsTest {
    @TempDir Path directory;
    @Test void missingConfigDefaultsOffWithoutWriting() throws Exception {
        Path path = directory.resolve("gameplay.json");
        assertFalse(GameplaySettings.load(path).marketReDeadFreeze()); assertFalse(Files.exists(path));
    }
    @Test void missingPreferenceDefaultsOff() {
        assertFalse(GameplaySettings.fromJson("{\"version\":1}").marketReDeadFreeze());
    }
    @Test void bothChoicesPersistAcrossReload() throws Exception {
        Path path = directory.resolve("config/gameplay.json");
        for (boolean enabled : new boolean[]{true, false}) {
            GameplaySettings.load(path).withMarketReDeadFreeze(enabled).save(path);
            assertEquals(enabled, GameplaySettings.load(path).marketReDeadFreeze());
        }
    }
    @Test void preservesUnrecognizedPreferencesWhenToggling() {
        var settings = GameplaySettings.fromJson("{\"version\":1,\"future\":{\"choice\":42}}").withMarketReDeadFreeze(true);
        assertTrue(settings.toJson().contains("\"choice\": 42"));
    }
    @Test void rejectsMalformedPreferenceWithoutOverwritingFile() throws Exception {
        Path path = directory.resolve("gameplay.json");
        for (String value : new String[]{"null", "1", "\"true\"", "{}"}) {
            String invalid = "{\"version\":1,\"marketReDeadFreeze\":" + value + "}";
            Files.writeString(path, invalid);
            assertThrows(IllegalArgumentException.class, () -> GameplaySettings.load(path));
            assertEquals(invalid, Files.readString(path));
        }
    }
    @Test void rejectsUnsupportedSchema() {
        assertThrows(IllegalArgumentException.class, () -> GameplaySettings.fromJson("{\"version\":2}"));
    }
}
