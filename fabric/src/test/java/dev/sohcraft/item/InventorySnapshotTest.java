package dev.sohcraft.item;

import dev.sohcraft.link.Proto;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class InventorySnapshotTest {
    @Test void durableSaveKeyReachesGuestsWithoutLeakingLocalAssetPaths() {
        byte[] data=new byte[Proto.INVENTORY_BYTES];var b=ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);b.putInt(12,1);
        String key="0123456789abcdef0123456789abcdef";
        System.arraycopy(key.getBytes(StandardCharsets.US_ASCII),0,data,1488,32);
        System.arraycopy("C:/private/game".getBytes(StandardCharsets.UTF_8),0,data,448,15);
        var state=InventorySnapshot.decode(data);assertTrue(state.validProfileKey());assertEquals(key,state.profileKey());
        var wire=state.networkBytes();assertEquals(key,InventorySnapshot.decode(wire).profileKey());
        for(int i=448;i<1472;i++)assertEquals(0,wire[i]);
    }
    @Test void readsNativeLayoutAndUnsignedItemCounts() {
        byte[] data=new byte[Proto.INVENTORY_BYTES];var b=ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(4,213).putInt(8,19).putInt(12,1).putInt(16,10).putInt(20,1).putInt(24,3).putInt(40,44).putInt(44,48);
        b.putShort(48+20*2,(short)4).putShort(48+113*2,(short)500);data[368+18]=20;data[368+9]=10;
        System.arraycopy("F:\\soh 9.2.3".getBytes(StandardCharsets.UTF_8),0,data,448,12);
        InventorySnapshot s=InventorySnapshot.decode(data);
        assertEquals(213,s.session());assertEquals(19,s.revision());assertEquals(4,s.count(20));assertEquals(500,s.count(113));
        assertEquals(18,s.slot(20));assertEquals(9,s.slot(10));assertEquals(255,s.slot(14));assertEquals(0,s.count(-1));
        assertEquals("F:\\soh 9.2.3",s.assetDirectory());
    }
    @Test void inactiveSavesNeverEraseTheMinecraftInventory(){assertNull(InventorySnapshot.decode(new byte[Proto.INVENTORY_BYTES]));}
    @Test void rejectsWrongProtocolLengths(){assertThrows(IllegalArgumentException.class,()->InventorySnapshot.decode(new byte[1400]));}
    @Test void catalogContainsBothHookshotsAndAllVanillaItemIds() {
        assertEquals(151,ItemDefinition.ALL.size());assertEquals("Hookshot",ItemDefinition.byId(10).name());
        assertFalse(ItemDefinition.byId(10).displayLists().isEmpty());assertFalse(ItemDefinition.byId(14).displayLists().isEmpty());
        assertFalse(ItemDefinition.byId(14).heldUse());assertTrue(ItemDefinition.byId(14).clickFiredTool());assertFalse(ItemDefinition.byId(0x6C).usable());
        assertEquals(151,ItemDefinition.ALL.stream().map(ItemDefinition::id).distinct().count());
    }
}
