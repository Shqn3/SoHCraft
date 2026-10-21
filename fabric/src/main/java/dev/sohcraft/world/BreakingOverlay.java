package dev.sohcraft.world;

/** Convert Minecraft's multiplicative monochrome cracks to an equivalent black alpha decal. */
public final class BreakingOverlay {
    public static int maskArgb(int argb) {
        int shade=(((argb>>>16)&255)+((argb>>>8)&255)+(argb&255))/3;
        return (((255-shade)*(argb>>>24)+127)/255)<<24;
    }
}
