package dev.sohcraft.item;

import com.google.gson.*;
import java.io.IOException;
import java.nio.file.*;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;
import static org.junit.jupiter.api.Assertions.*;

class InventoryProfileStoreTest {
    @TempDir Path directory;
    static final String A="0123456789abcdef0123456789abcdef",B="abcdef0123456789abcdef0123456789";
    static JsonObject inventory(int count) {
        return JsonParser.parseString("{items:[{slot:12,stack:{id:'minecraft:diamond',count:"+count+",components:{'minecraft:custom_name':'Keepsake'}}}],selected:3,level:5,experience:67,progress:0.25}").getAsJsonObject();
    }
    @Test void missingFileDoesNotCreateOrMigrateAnything() throws Exception {
        Path file=directory.resolve("profiles.json");assertTrue(InventoryProfileStore.load(file).isEmpty());assertFalse(Files.exists(file));
    }
    @Test void separateInventoriesAndComponentsSurviveRestart() throws Exception {
        Path file=directory.resolve("data/player.json");var store=new InventoryProfileStore();
        store.put(A,inventory(13));store.put(B,inventory(7));store.activate(B);store.save(file);
        var loaded=InventoryProfileStore.load(file);assertEquals(inventory(13),loaded.get(A));assertEquals(inventory(7),loaded.get(B));
        loaded.put(B,inventory(9));loaded.save(file);loaded=InventoryProfileStore.load(file);
        assertEquals(inventory(13),loaded.get(A));assertEquals(inventory(9),loaded.get(B));
        try(var files=Files.list(file.getParent())){assertEquals(1,files.count());}
    }
    @Test void snapshotsAndFailedCandidateChangesCannotMutateSavedBag() throws Exception {
        var store=new InventoryProfileStore();var input=inventory(13);store.put(A,input);input.remove("items");
        var read=store.get(A);read.remove("items");var next=store.copy();next.put(A,inventory(1));
        assertEquals(inventory(13),store.get(A));assertNull(store.get(B));
    }
    @Test void corruptOrUnknownFilesAreRetained() throws Exception {
        Path file=directory.resolve("profiles.json");
        for(String bad:new String[]{"{broken","{version:2,profiles:{}}","{version:1,profiles:{evil:{}}}","{}"}) {
            Files.writeString(file,bad);assertThrows(IOException.class,()->InventoryProfileStore.load(file));assertEquals(bad,Files.readString(file));
        }
    }
    @Test void invalidProfileKeyCannotBecomeAFilePathOrAlias() {
        var store=new InventoryProfileStore();assertThrows(IllegalArgumentException.class,()->store.put("../file1",inventory(1)));
        assertThrows(IllegalArgumentException.class,()->store.put(A.toUpperCase(),inventory(1)));assertTrue(store.isEmpty());
    }
}
