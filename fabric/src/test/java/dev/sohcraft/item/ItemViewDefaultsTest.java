package dev.sohcraft.item;
import static org.junit.jupiter.api.Assertions.*;
import java.nio.file.*;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

class ItemViewDefaultsTest {
    @TempDir Path directory;
    @Test void missingConfigUsesShippedPersonalAdjustmentsWithoutWritingFiles() throws Exception {
        Path path=directory.resolve("views.json");var s=ItemViewSettings.loadOrDefaults(path);
        var t=s.get("bow",ItemViewSettings.View.FIRST_PERSON);
        assertEquals(1.25f,t.scale());assertEquals(3,t.x());assertEquals(-90,t.rotationX());assertFalse(Files.exists(path));
    }
    @Test void existingEmptyConfigStillMeansOriginalTransforms() throws Exception {
        Path path=directory.resolve("views.json");new ItemViewSettings().save(path);String original=Files.readString(path);
        assertEquals(ItemViewSettings.Transform.DEFAULT,ItemViewSettings.loadOrDefaults(path).get("bow",ItemViewSettings.View.FIRST_PERSON));
        assertEquals(original,Files.readString(path));
    }
    @Test void existingEditsRemainExactOverrides() throws Exception {
        Path path=directory.resolve("views.json");var custom=new ItemViewSettings();
        var pose=new ItemViewSettings.Transform(.8f,1,2,3,4,5,6);custom.set("bow",ItemViewSettings.View.THIRD_PERSON,pose);custom.save(path);
        assertEquals(pose,ItemViewSettings.loadOrDefaults(path).get("bow",ItemViewSettings.View.THIRD_PERSON));
        assertEquals(ItemViewSettings.Transform.DEFAULT,ItemViewSettings.loadOrDefaults(path).get("bow",ItemViewSettings.View.FIRST_PERSON));
    }
    @Test void defaultsAreIndependentCopiesAndIncludeBlockingPoses() {
        var a=ItemViewSettings.bundledDefaults();var b=ItemViewSettings.bundledDefaults();
        var view=ItemViewSettings.View.FIRST_PERSON_BLOCKING;var original=b.get("shield_hylian",view);
        assertNotEquals(ItemViewSettings.Transform.DEFAULT,original);
        a.set("shield_hylian",view,ItemViewSettings.Transform.DEFAULT);assertEquals(original,b.get("shield_hylian",view));
    }
    @Test void allBundledProfilesRoundTripWithoutLoss() {
        var a=ItemViewSettings.bundledDefaults();assertEquals(a.toJson(),ItemViewSettings.fromJson(a.toJson()).toJson());
        assertEquals(ItemViewSettings.Transform.DEFAULT,a.get("future_item",ItemViewSettings.View.FIRST_PERSON));
    }
}
