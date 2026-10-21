package dev.sohcraft.item;

import java.nio.*;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class ZeldaAmmoTest {
    private static InventorySnapshot state(int session,int arrows,int seeds,int magic,int ack) {
        byte[] b=EquippedLoadoutTest.save();for(int id:new int[]{3,4,6,12,18})EquippedLoadoutTest.own(b,id,1);
        b[395]=(byte)arrows;b[398]=(byte)seeds;
        ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN).putInt(4,session).putInt(44,magic).putInt(1480,ack);
        return InventorySnapshot.decode(b);
    }
    @Test void lastArrowCannotBeFiredTwiceBeforeNativeAcknowledgement() {
        ZeldaAmmo ammo=new ZeldaAmmo();var s=state(10,1,10,20,0);
        assertEquals(1,ammo.reserve(s,3));assertEquals(0,ammo.reserve(s,3));assertTrue(ammo.available(s,6));
        assertFalse(ammo.available(state(10,0,10,20,1),3));assertTrue(ammo.available(state(10,1,10,20,1),3));
    }
    @Test void elementalShotsReserveSharedMagicAcrossDifferentBowVariants() {
        ZeldaAmmo ammo=new ZeldaAmmo();var s=state(10,20,20,8,0);
        assertEquals(1,ammo.reserve(s,4));assertFalse(ammo.available(s,18));assertEquals(2,ammo.reserve(s,12));assertEquals(0,ammo.reserve(s,4));
    }
    @Test void loadingAnotherSaveDiscardsOldReservations() {
        ZeldaAmmo ammo=new ZeldaAmmo();assertEquals(1,ammo.reserve(state(10,1,0,0,0),3));
        assertEquals(1,ammo.reserve(state(11,1,0,0,0),3));
    }
    @Test void emptyAmmoAndInsufficientMagicNeverSpawnAShot() {
        ZeldaAmmo ammo=new ZeldaAmmo();assertEquals(0,ammo.reserve(state(1,0,0,48,0),3));
        assertEquals(0,ammo.reserve(state(1,30,0,3,0),4));assertEquals(0,ammo.reserve(state(1,30,0,7,0),18));
    }
}
