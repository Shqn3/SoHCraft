package dev.sohcraft.world;
import static org.junit.jupiter.api.Assertions.*;
import org.junit.jupiter.api.Test;

class TerrainPolicyTest {
    @Test void newWorldsDisableMining() { assertFalse(TerrainPolicy.DEFAULT.enabled());assertTrue(TerrainPolicy.DEFAULT.accepts(0)); }
    @Test void disablingDoesNotRestoreExistingHoles() {
        var p=new TerrainPolicy(true,7).withEnabled(false);assertFalse(p.enabled());assertTrue(p.accepts(7));
    }
    @Test void resetInvalidatesUnloadedChunkMasksToo() {
        var p=new TerrainPolicy(true,7).reset();assertTrue(p.enabled());assertFalse(p.accepts(7));assertTrue(p.accepts(8));
    }
    @Test void separateWorldsDoNotShareResets() {
        var a=TerrainPolicy.DEFAULT.reset();var b=TerrainPolicy.DEFAULT;assertFalse(a.accepts(0));assertTrue(b.accepts(0));
    }
    @Test void invalidGenerationsCannotReactivateOldHoles() {
        assertThrows(IllegalArgumentException.class,()->new TerrainPolicy(true,-1));
        assertThrows(ArithmeticException.class,()->new TerrainPolicy(true,Integer.MAX_VALUE).reset());
    }
}
