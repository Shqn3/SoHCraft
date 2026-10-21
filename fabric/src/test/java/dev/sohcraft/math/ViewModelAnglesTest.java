package dev.sohcraft.math;

import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class ViewModelAnglesTest {
    private static void assertSway(float look, float bob, float previous, float expectedBob, float expectedPrevious) {
        float current = ViewModelAngles.nearest(bob, look);
        float old = ViewModelAngles.nearest(previous, current);
        assertEquals(expectedBob, current, 0.0001F);
        assertEquals(expectedPrevious, old, 0.0001F);
        for (float partial : new float[]{0, 0.25F, 0.5F, 0.75F, 1}) {
            float interpolated = old + partial * (current - old);
            assertTrue(Math.abs(look - interpolated) <= 3, "Hand sway jumped at partial tick " + partial);
        }
    }

    @Test void crossesNorthClockwiseWithoutFullTurnSway() {
        assertSway(-179, 179, 178, -181, -182);
    }

    @Test void crossesNorthCounterclockwiseWithoutFullTurnSway() {
        assertSway(179, -179, -178, 181, 182);
    }

    @Test void handlesExactBoundaryAndRepeatedCrossings() {
        float bob = 179, old = 178;
        for (float look : new float[]{180, -180, -179, 180, 179, -180, -179, 180}) {
            bob = ViewModelAngles.nearest(bob, look);
            old = ViewModelAngles.nearest(old, bob);
            assertTrue(Math.abs(look - bob) < 4);
            assertTrue(Math.abs(old - bob) < 4);
            old = bob;
            bob += (look - bob) * 0.5F; // Minecraft's actual vanilla hand-sway tick.
        }
    }

    @Test void normalTurningRetainsVanillaSway() {
        assertEquals(42, ViewModelAngles.nearest(42, 50));
        assertEquals(-65, ViewModelAngles.nearest(-65, -70));
        assertEquals(179, ViewModelAngles.nearest(179, 0));
    }

    @Test void rebasesEquivalentMultiTurnAngles() {
        assertEquals(181, ViewModelAngles.nearest(-899, 179));
        assertEquals(-181, ViewModelAngles.nearest(899, -179));
        assertEquals(721, ViewModelAngles.nearest(1, 720));
    }
}
