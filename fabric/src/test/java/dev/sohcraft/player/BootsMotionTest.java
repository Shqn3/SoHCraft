package dev.sohcraft.player;
import dev.sohcraft.link.Proto;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class BootsMotionTest {
    private BootsMotion.Hover armed(){var h=new BootsMotion.Hover();assertFalse(h.tick(true,true,0,1,2));return h;}
    @Test void walkOffSupportsForOriginalNineteenTicks() {
        var h=armed();for(int i=0;i<19;i++)assertTrue(h.tick(true,false,-.08,1,2));
        assertFalse(h.tick(true,false,-.08,1,2));assertFalse(h.active());
        for(int i=0;i<100;i++)assertFalse(h.tick(true,false,-1,1,2));
    }
    @Test void onlyLandingRechargesTheBoots() {
        var h=armed();for(int i=0;i<25;i++)h.tick(true,false,-1,1,2);
        h.tick(true,true,0,1,2);assertTrue(h.tick(true,false,-.08,1,2));
    }
    @Test void equippingMidairCannotCreateSupport() {
        var h=new BootsMotion.Hover();for(int i=0;i<30;i++)assertFalse(h.tick(true,false,-1,1,2));
        h=armed();assertFalse(h.tick(false,false,-1,1,2));assertFalse(h.tick(true,false,-1,1,2));
    }
    @Test void jumpsConsumeTimeWithoutSuppressingAscent() {
        var h=armed();for(int i=0;i<10;i++)assertFalse(h.tick(true,false,.1,1,2));
        for(int i=0;i<9;i++)assertTrue(h.tick(true,false,-.08,1,2));
        assertFalse(h.tick(true,false,-.08,1,2));
    }
    @Test void waterControlHandoffsAndTeleportsCannotLeaveStaleHover() {
        var h=armed();assertTrue(h.tick(true,false,-1,1,2));
        assertFalse(h.tick(true,false,-1,2,2));
        h=armed();assertFalse(h.tick(true,false,-1,1,3));
        h=armed();assertFalse(h.tick(false,false,-1,1,2));
        h=armed();assertFalse(h.tick(true,false,Double.NaN,1,2));
    }
    @Test void stateBelongsToEachPlayer() {
        var host=armed();var guest=new BootsMotion.Hover();assertTrue(host.tick(true,false,-1,1,2));
        assertFalse(guest.tick(true,false,-1,1,2));guest.reset();assertTrue(host.active());
    }
    @Test void ironBootsSinkAndRejectUpwardBuoyancy() {
        assertEquals(-.01,BootsMotion.sink(.3));assertEquals(-.01,BootsMotion.sink(0));
        assertEquals(-.5,BootsMotion.sink(-2));double v=0;
        for(int i=0;i<60;i++)v=BootsMotion.sink(v);assertEquals(-.5,v);
    }
    @Test void equipmentOnlyOwnsOrdinarySteveMovement() {
        assertTrue(BootsMotion.active(Proto.SKY_IN_GAME,false));assertTrue(BootsMotion.active(Proto.SKY_IN_GAME|Proto.SKY_NATIVE_CAMERA,false));
        assertFalse(BootsMotion.active(0,false));assertFalse(BootsMotion.active(Proto.SKY_IN_GAME,true));
        for(int flag:new int[]{Proto.SKY_LOADING,Proto.SKY_MENU_OPEN,Proto.SKY_NATIVE_PLAYER,Proto.SKY_LINK_CONTROL})
            assertFalse(BootsMotion.active(Proto.SKY_IN_GAME|flag,false));
    }
}
