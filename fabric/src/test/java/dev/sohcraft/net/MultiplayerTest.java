package dev.sohcraft.net;

import dev.sohcraft.item.*;
import dev.sohcraft.link.*;
import dev.sohcraft.combat.HealthExchange;
import java.util.*;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class MultiplayerTest {
    private static InventorySnapshot inventory(int session) {
        int[] counts=new int[160];counts[3]=1;
        byte[] slots=new byte[24];Arrays.fill(slots,(byte)255);slots[3]=3;
        byte[] buttons={(byte)255,3,(byte)255,(byte)255};
        byte[] ammo=new byte[16];ammo[3]=1;
        return new InventorySnapshot(session,1,3,1,0,0,0,0,42,8,counts,slots,"C:/private/local/game/assets",buttons,ammo,0);
    }
    private static NativeState state() {
        var sky=new SkyLink.SkyState();sky.flags=Proto.SKY_IN_GAME;sky.healthSession=7;sky.healthRevision=1;sky.health=6;sky.maxHealth=6;
        return new NativeState(inventory(7),sky,List.of());
    }
    @Test void pastedE4mcUrl(){assertEquals("test-name.e4mc.link",JoinAddress.normalize(" https://test-name.e4mc.link/ "));}
    @Test void lanAndPorts(){assertEquals("127.0.0.1:25599",JoinAddress.normalize("127.0.0.1:25599"));assertEquals("[::1]:25565",JoinAddress.normalize("[::1]:25565"));}
    @Test void badPorts(){for(String s:List.of("localhost:0","localhost:65536","localhost:abc","localhost:"))assertThrows(IllegalArgumentException.class,()->JoinAddress.normalize(s));}
    @Test void rejectPathsAndCredentials(){for(String s:List.of("https://example.com/private","name@host","a b.e4mc.link","example.com?token=123",""))assertThrows(IllegalArgumentException.class,()->JoinAddress.normalize(s));}
    @Test void invalidHost(){for(String s:List.of("host..name","-name","[badipv6]:1","ftp://host"))assertThrows(IllegalArgumentException.class,()->JoinAddress.normalize(s));}
    @Test void publicInventoryOmitsLocalPath(){
        var original=inventory(7);var bytes=original.networkBytes();var received=InventorySnapshot.decode(bytes);
        assertEquals("",received.assetDirectory());assertEquals(original.loadout(),received.loadout());
        assertEquals(original.session(),received.session());assertEquals(original.ammo(3),received.ammo(3));
        for(int i=448;i<1472;i++)assertEquals(0,bytes[i]);
    }
    @Test void rejectInvalidHealth(){
        var state=state();assertTrue(state.valid());state.sky().health=Float.NaN;assertFalse(state.valid());
        state.sky().health=7;assertFalse(state.valid());state.sky().health=6;state.sky().healthDeltaBaseline=Double.POSITIVE_INFINITY;assertFalse(state.valid());
    }
    @Test void rejectInvalidActorDimensions(){
        var state=state();var actor=new SkyLink.Actor(1,Proto.ACTOR_ATTACKABLE,0,0,0,0,-1,1,1,1,"test");
        assertFalse(new NativeState(state.inventory(),state.sky(),List.of(actor)).valid());
    }
    @Test void guestAmmoReservationsAreIndependent(){
        var host=new ZeldaAmmo();var guest=new ZeldaAmmo();var h=inventory(7);var g=inventory(8);
        assertNotEquals(0,guest.reserve(g,3));assertEquals(0,guest.reserve(g,3));assertTrue(host.available(h,3));
        assertNotEquals(0,host.reserve(h,3));assertEquals(0,host.reserve(h,3));
        assertTrue(guest.available(inventory(9),3));assertFalse(host.available(h,3));
    }
    @Test void guestHealthDamageDoesNotChangeHostLedger(){
        var host=new HealthExchange();var guest=new HealthExchange();var h=new Object();var g=new Object();
        host.observe(h,6,7);guest.observe(g,6,8);guest.observe(g,4,8);
        assertEquals(0,host.snapshot().delta());assertEquals(-2,guest.snapshot().delta());
        assertEquals(4,guest.reconcile(g,4,6,8,1,6,0));assertEquals(6,host.reconcile(h,6,6,7,1,6,0));
    }
}
