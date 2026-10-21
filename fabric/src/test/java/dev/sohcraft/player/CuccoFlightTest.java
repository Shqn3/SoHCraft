package dev.sohcraft.player;
import dev.sohcraft.link.Proto;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
class CuccoFlightTest {
    private static final int HELD=Proto.SKY_IN_GAME|Proto.SKY_CUCCO;
    @Test void onlyLiveMinecraftCarrierDescends() {
        assertTrue(CuccoFlight.active(HELD,false,0));assertTrue(CuccoFlight.active(HELD,false,-3));
        for(int flag:new int[]{Proto.SKY_LOADING,Proto.SKY_MENU_OPEN,Proto.SKY_NATIVE_PLAYER,Proto.SKY_LINK_CONTROL})
            assertFalse(CuccoFlight.active(HELD|flag,false,-1));
        assertFalse(CuccoFlight.active(Proto.SKY_IN_GAME,false,-1));assertFalse(CuccoFlight.active(Proto.SKY_CUCCO,false,-1));
        assertFalse(CuccoFlight.active(HELD,true,-1));assertFalse(CuccoFlight.active(HELD,false,Double.NaN));
    }
    @Test void originalDescentRateAndAcceleration() {
        assertEquals(.0125,CuccoFlight.GRAVITY);assertEquals(.05,CuccoFlight.MAX_FALL_SPEED);
        double y=0,v=0;for(int i=0;i<24;i++){v=CuccoFlight.descend(v);y+=v;assertTrue(v>=-.05);}
        assertEquals(-.05,v,1e-12);assertEquals(-1.125,y,1e-12);
        assertEquals(-.05,CuccoFlight.descend(-4),1e-12); // Grabbing during a fall stops a dangerous descent.
    }
    @Test void jumpingAndOtherMovementStayNormal() {
        assertFalse(CuccoFlight.active(HELD,false,.42));assertEquals(.42,CuccoFlight.descend(.42));
        assertTrue(CuccoFlight.active(HELD|Proto.SKY_NATIVE_CAMERA,false,-.02)); // Fixed camera still floats.
        assertFalse(CuccoFlight.active(HELD,true,-.02)); // Water, flight, riding or death.
    }
    @Test void releaseDoesNotLeaveAnEffectOrChangeOtherPlayers() {
        int carrier=HELD,other=Proto.SKY_IN_GAME;assertTrue(CuccoFlight.active(carrier,false,-.05));
        assertFalse(CuccoFlight.active(other,false,-.05));
        carrier&=~Proto.SKY_CUCCO;assertFalse(CuccoFlight.active(carrier,false,-.05));
        double ordinary=(-.05-.08)*.98;assertTrue(ordinary<-.1);
    }
}
