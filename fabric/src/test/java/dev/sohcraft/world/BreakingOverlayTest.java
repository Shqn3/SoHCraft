package dev.sohcraft.world;

import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class BreakingOverlayTest {
    @Test void multiplicativeCracksBecomeBlackAlphaWithoutWhiteBoxes() {
        assertEquals(0,BreakingOverlay.maskArgb(0xffffffff));assertEquals(0xff000000,BreakingOverlay.maskArgb(0xff000000));
        assertEquals(0x7f000000,BreakingOverlay.maskArgb(0xff808080));assertEquals(0x80000000,BreakingOverlay.maskArgb(0x80000000));
        assertEquals(0,BreakingOverlay.maskArgb(0x00000000));
    }
    @Test void alphaBlendMatchesTheOriginalMultiplicativeShade() {
        for(int shade=0;shade<256;shade++)for(int background:new int[]{0,63,128,255}) {
            int alpha=BreakingOverlay.maskArgb(0xff000000|shade<<16|shade<<8|shade)>>>24;
            assertEquals(background*shade/255,background*(255-alpha)/255);
        }
    }
}
