package dev.sohcraft.math;

/** Keep vanilla's linearly interpolated hand-sway history beside the current look angle. */
public final class ViewModelAngles {
    private ViewModelAngles() {}

    public static float nearest(float angle, float reference) {
        double delta = ((double) angle - reference) % 360.0;
        if (delta >= 180.0) delta -= 360.0;
        if (delta < -180.0) delta += 360.0;
        return (float) (reference + delta);
    }
}
