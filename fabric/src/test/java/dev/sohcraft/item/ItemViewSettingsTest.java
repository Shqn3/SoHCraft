package dev.sohcraft.item;

import static org.junit.jupiter.api.Assertions.*;
import java.nio.file.*;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

class ItemViewSettingsTest {
    @TempDir Path directory;
    private static final ItemViewSettings.View FIRST = ItemViewSettings.View.FIRST_PERSON, THIRD = ItemViewSettings.View.THIRD_PERSON;
    private static final ItemViewSettings.Transform CUSTOM = new ItemViewSettings.Transform(1.5f, 2, -3, 4);
    @Test void newItemsUseOriginalAppearance() { assertEquals(ItemViewSettings.Transform.DEFAULT, new ItemViewSettings().get("mirror_shield", FIRST)); }
    @Test void firstAndThirdPersonStayIndependent() {
        var settings = new ItemViewSettings(); settings.set("mirror_shield", FIRST, CUSTOM);
        assertEquals(CUSTOM, settings.get("mirror_shield", FIRST)); assertEquals(ItemViewSettings.Transform.DEFAULT, settings.get("mirror_shield", THIRD));
    }
    @Test void itemsStayIndependent() {
        var settings = new ItemViewSettings(); settings.set("mirror_shield", FIRST, CUSTOM);
        assertEquals(ItemViewSettings.Transform.DEFAULT, settings.get("lens_of_truth", FIRST));
    }
    @Test void cancelDraftLeavesSavedValuesAlone() {
        var saved = new ItemViewSettings(); saved.set("mirror_shield", FIRST, CUSTOM); var draft = saved.copy();
        draft.set("mirror_shield", FIRST, ItemViewSettings.Transform.DEFAULT); assertEquals(CUSTOM, saved.get("mirror_shield", FIRST));
    }
    @Test void restartRetainsBothViewsAndUnknownItemKeys() throws Exception {
        var settings = new ItemViewSettings(); settings.set("future_item", FIRST, CUSTOM);
        var third = new ItemViewSettings.Transform(.25f, -32, 32, .125f); settings.set("future_item", THIRD, third);
        Path path = directory.resolve("config/views.json"); settings.save(path); var loaded = ItemViewSettings.load(path);
        assertEquals(CUSTOM, loaded.get("future_item", FIRST)); assertEquals(third, loaded.get("future_item", THIRD));
    }
    @Test void resetOneViewKeepsOtherView() {
        var settings = new ItemViewSettings(); settings.set("shield", FIRST, CUSTOM); settings.set("shield", THIRD, CUSTOM);
        settings.set("shield", FIRST, ItemViewSettings.Transform.DEFAULT);
        assertEquals(ItemViewSettings.Transform.DEFAULT, settings.get("shield", FIRST)); assertEquals(CUSTOM, settings.get("shield", THIRD));
    }
    @Test void missingFileDoesNotCreateOrOverwriteAnything() throws Exception {
        Path path = directory.resolve("views.json"); assertEquals(ItemViewSettings.Transform.DEFAULT, ItemViewSettings.load(path).get("shield", FIRST)); assertFalse(Files.exists(path));
    }
    @Test void partialTransformKeepsDefaultFields() {
        var settings = ItemViewSettings.fromJson("{\"version\":1,\"items\":{\"shield\":{\"thirdPerson\":{\"x\":2}}}}");
        assertEquals(new ItemViewSettings.Transform(1, 2, 0, 0), settings.get("shield", THIRD));
    }
    @Test void rejectsInvalidSizesAndOffsets() {
        for (float size : new float[]{0, -.1f, 4.01f, Float.NaN, Float.POSITIVE_INFINITY}) assertThrows(IllegalArgumentException.class, () -> new ItemViewSettings.Transform(size, 0, 0, 0));
        for (float offset : new float[]{-32.01f, 32.01f, Float.NaN, Float.NEGATIVE_INFINITY}) assertThrows(IllegalArgumentException.class, () -> new ItemViewSettings.Transform(1, offset, 0, 0));
    }
    @Test void corruptFilesAreReportedAndPreserved() throws Exception {
        Path path = directory.resolve("views.json"); String invalid = "{\"version\":1,\"items\":{\"shield\":{\"firstPerson\":{\"scale\":0}}}}"; Files.writeString(path, invalid);
        assertThrows(IllegalArgumentException.class, () -> ItemViewSettings.load(path)); assertEquals(invalid, Files.readString(path));
    }
    @Test void newerSchemaIsReported() { assertThrows(IllegalArgumentException.class, () -> ItemViewSettings.fromJson("{\"version\":2,\"items\":{}}")); }
    @Test void legacySizeAndOffsetsLoadWithoutRotationOrDataLoss() {
        var settings = ItemViewSettings.fromJson("{\"version\":1,\"items\":{\"shield\":{\"firstPerson\":{\"scale\":1.5,\"x\":2,\"y\":-3,\"z\":4}}}}");
        assertEquals(CUSTOM, settings.get("shield", FIRST));
        assertEquals(0, settings.get("shield", FIRST).rotationX()); assertEquals(0, settings.get("shield", FIRST).rotationY()); assertEquals(0, settings.get("shield", FIRST).rotationZ());
    }
    @Test void rotationsRoundTripWithIndependentViewsAndExistingOffsets() throws Exception {
        var settings = new ItemViewSettings();
        var first = new ItemViewSettings.Transform(1.5f, 2, -3, 4, 90, -45, 30);
        var third = new ItemViewSettings.Transform(.5f, -2, 3, -4, -180, 180, .125f);
        settings.set("shield", FIRST, first); settings.set("shield", THIRD, third);
        Path path = directory.resolve("views.json"); settings.save(path); var loaded = ItemViewSettings.load(path);
        assertEquals(first, loaded.get("shield", FIRST)); assertEquals(third, loaded.get("shield", THIRD));
    }
    @Test void rotationOnlyProfileIsRetainedAndCanBeReset() {
        var settings = new ItemViewSettings(); var rotation = new ItemViewSettings.Transform(1, 0, 0, 0, 0, 90, 0);
        settings.set("shield", FIRST, rotation); assertEquals(rotation, ItemViewSettings.fromJson(settings.toJson()).get("shield", FIRST));
        settings.set("shield", FIRST, ItemViewSettings.Transform.DEFAULT);
        assertFalse(settings.toJson().contains("shield"));
    }
    @Test void rejectsInvalidRotationOnEveryAxis() {
        for (float angle : new float[]{-180.01f, 180.01f, Float.NaN, Float.POSITIVE_INFINITY}) {
            assertThrows(IllegalArgumentException.class, () -> new ItemViewSettings.Transform(1, 0, 0, 0, angle, 0, 0));
            assertThrows(IllegalArgumentException.class, () -> new ItemViewSettings.Transform(1, 0, 0, 0, 0, angle, 0));
            assertThrows(IllegalArgumentException.class, () -> new ItemViewSettings.Transform(1, 0, 0, 0, 0, 0, angle));
        }
    }
    @Test void overwriteProducesCompleteJsonAndNoTemporaryFiles() throws Exception {
        Path path = directory.resolve("views.json"); new ItemViewSettings().save(path); var settings = new ItemViewSettings(); settings.set("shield", FIRST, CUSTOM); settings.save(path);
        assertEquals(CUSTOM, ItemViewSettings.load(path).get("shield", FIRST));
        try (var files = Files.list(directory)) { assertEquals(1, files.count()); }
    }
    @Test void legacyHeldAnglesDoNotAffectBlockingPose() {
        var settings = ItemViewSettings.fromJson("{\"version\":1,\"items\":{\"shield\":{\"firstPerson\":{\"x\":2,\"rotationZ\":45}}}}");
        assertEquals(new ItemViewSettings.Transform(1,2,0,0,0,0,45), settings.get("shield", FIRST));
        assertEquals(ItemViewSettings.Transform.DEFAULT, settings.get("shield", FIRST.withBlocking(true)));
    }
    @Test void allFourPosesPersistIndependently() throws Exception {
        var settings = new ItemViewSettings(); int i = 0;
        for (var view : ItemViewSettings.View.values()) settings.set("shield", view, new ItemViewSettings.Transform(1,++i,0,0,0,i*20,0));
        Path path = directory.resolve("views.json"); settings.save(path); var loaded = ItemViewSettings.load(path); i = 0;
        for (var view : ItemViewSettings.View.values()) assertEquals(new ItemViewSettings.Transform(1,++i,0,0,0,i*20,0), loaded.get("shield", view));
    }
    @Test void resettingBlockingKeepsHeldAndOtherBlockingView() {
        var settings = new ItemViewSettings();
        for (var view : ItemViewSettings.View.values()) settings.set("shield", view, CUSTOM);
        settings.set("shield", FIRST.withBlocking(true), ItemViewSettings.Transform.DEFAULT);
        assertEquals(ItemViewSettings.Transform.DEFAULT, settings.get("shield", FIRST.withBlocking(true)));
        for (var view : new ItemViewSettings.View[]{FIRST, THIRD, THIRD.withBlocking(true)}) assertEquals(CUSTOM, settings.get("shield", view));
    }
    @Test void blockingDraftDoesNotMutateSavedProfiles() {
        var saved = new ItemViewSettings(); saved.set("shield", FIRST, CUSTOM); saved.set("shield", FIRST.withBlocking(true), CUSTOM);
        var draft = saved.copy(); draft.set("shield", FIRST.withBlocking(true), ItemViewSettings.Transform.DEFAULT); draft.set("shield", THIRD, CUSTOM);
        assertEquals(CUSTOM, saved.get("shield", FIRST.withBlocking(true))); assertEquals(ItemViewSettings.Transform.DEFAULT, saved.get("shield", THIRD));
        assertEquals(CUSTOM, draft.get("shield", FIRST));
    }
    @Test void selectingPoseRetainsPerspectiveAndCanReturnToHeld() {
        for (var view : ItemViewSettings.View.values()) {
            assertEquals(view.withBlocking(false), view.withBlocking(true).withBlocking(false));
            assertNotEquals(view.withBlocking(false), view.withBlocking(true));
            assertEquals(view.withBlocking(true), view.withBlocking(true).withBlocking(true));
        }
        assertEquals(ItemViewSettings.View.FIRST_PERSON_BLOCKING, FIRST.withBlocking(true));
        assertEquals(ItemViewSettings.View.THIRD_PERSON_BLOCKING, THIRD.withBlocking(true));
    }
}
