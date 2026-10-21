package dev.sohcraft.item;

import dev.sohcraft.link.Proto;
import java.nio.*;
import java.util.*;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class EquippedLoadoutTest {
    static byte[] save() {
        byte[] b=new byte[Proto.INVENTORY_BYTES];ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN).putInt(12,1);
        Arrays.fill(b,1472,1476,(byte)255);return b;
    }
    static void own(byte[] b,int item,int count){ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN).putShort(48+item*2,(short)count);}
    @Test void questsAmmoAndUnequippedWeaponsNeverFillMinecraftSlots() {
        byte[] b=save();for(int id:new int[]{59,10,14,3,132,118,146,113})own(b,id,1);
        b[1472]=59;b[1473]=10;b[1474]=14;
        assertEquals(Set.of(59,10,14),InventorySnapshot.decode(b).loadout());
    }
    @Test void changingAButtonReplacesItsMirrorWithoutDeletingOwnership() {
        byte[] b=save();own(b,10,1);own(b,14,1);b[1473]=10;
        assertEquals(Set.of(10),InventorySnapshot.decode(b).loadout());b[1473]=14;
        var state=InventorySnapshot.decode(b);assertEquals(Set.of(14),state.loadout());assertEquals(1,state.count(10));
    }
    @Test void elementalBowButtonsUseBowAndArrowOwnership() {
        byte[] b=save();own(b,3,1);own(b,4,1);b[1473]=56;
        assertEquals(Set.of(56),InventorySnapshot.decode(b).loadout());own(b,3,0);
        assertTrue(InventorySnapshot.decode(b).loadout().isEmpty());
    }
    @Test void shieldFollowsEquippedGearAndDuplicatesUseOneSlot() {
        byte[] b=save();own(b,10,1);own(b,64,1);b[1473]=b[1474]=10;
        ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN).putInt(28,3<<20);
        assertEquals(Set.of(10),InventorySnapshot.decode(b).loadout());assertEquals(64,InventorySnapshot.decode(b).shield());
    }
    @Test void lastExplosiveKeepsItsEquippedMirrorSoTheHeldActorCanBeReleased() {
        byte[] b=save();Arrays.fill(b,368,392,(byte)255);
        b[368+2]=ItemIds.BOMB;b[368+8]=ItemIds.BOMBCHU;
        b[1473]=ItemIds.BOMB;b[1474]=ItemIds.BOMBCHU;
        var empty=InventorySnapshot.decode(b);
        assertEquals(0,empty.count(ItemIds.BOMB));assertEquals(0,empty.count(ItemIds.BOMBCHU));
        assertEquals(Set.of(ItemIds.BOMB,ItemIds.BOMBCHU),empty.loadout());
    }
    @Test void emptyAmmoNeverGrantsAnUnownedExplosive() {
        byte[] b=save();Arrays.fill(b,368,392,(byte)255);
        b[1473]=ItemIds.BOMB;b[1474]=ItemIds.BOMBCHU;
        var empty=InventorySnapshot.decode(b);
        assertFalse(empty.owns(ItemIds.BOMB));assertFalse(empty.owns(ItemIds.BOMBCHU));
        assertTrue(empty.loadout().isEmpty());
    }
}
