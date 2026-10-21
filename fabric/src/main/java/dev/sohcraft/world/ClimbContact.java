package dev.sohcraft.world;

/** Exact triangle/box contact prevents a climbable wall's rectangular bounds
 * from turning adjacent air or an ordinary wall into a ladder. */
public final class ClimbContact {
    private ClimbContact() {}
    public static boolean touches(SkyTri t, double x, double y, double z, double radius, double height) {
        if (!t.climbable || Math.abs(t.ny) >= SkyTri.WALKABLE_NY || !Double.isFinite(x+y+z+radius+height)) return false;
        double h = Math.min(height, 1.0), cy = y+h*0.5;
        double[] half = {radius+0.08, h*0.5, radius+0.08};
        double[][] p = {{t.ax-x,t.ay-cy,t.az-z},{t.bx-x,t.by-cy,t.bz-z},{t.cx-x,t.cy-cy,t.cz-z}};
        if (separated(p,half,1,0,0) || separated(p,half,0,1,0) || separated(p,half,0,0,1)
            || separated(p,half,t.nx,t.ny,t.nz)) return false;
        for (int i=0;i<3;i++) {
            double[] a=p[i],b=p[(i+1)%3];
            double ex=b[0]-a[0],ey=b[1]-a[1],ez=b[2]-a[2];
            if (separated(p,half,0,ez,-ey) || separated(p,half,-ez,0,ex) || separated(p,half,ey,-ex,0)) return false;
        }
        return true;
    }
    private static boolean separated(double[][] p,double[] half,double x,double y,double z) {
        double lo=Double.POSITIVE_INFINITY,hi=Double.NEGATIVE_INFINITY;
        for (double[] v:p) {double d=v[0]*x+v[1]*y+v[2]*z;lo=Math.min(lo,d);hi=Math.max(hi,d);}
        double r=half[0]*Math.abs(x)+half[1]*Math.abs(y)+half[2]*Math.abs(z);
        return lo>r+1e-9 || hi < -r-1e-9;
    }
}
