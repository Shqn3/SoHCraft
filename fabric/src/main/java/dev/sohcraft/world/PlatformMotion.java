package dev.sohcraft.world;

/** Exact affine platform motion, using the same previous-to-current transform as Zelda. */
public final class PlatformMotion {
    private PlatformMotion() {}
    public static final class Transform {
        private final double x,y,z;
        private final double[] m,inverse;
        public Transform(double x,double y,double z,double[] matrix) {
            if(matrix.length!=9 || !Double.isFinite(x+y+z))throw new IllegalArgumentException("Invalid platform transform");
            for(double v:matrix)if(!Double.isFinite(v))throw new IllegalArgumentException("Invalid platform matrix");
            this.x=x;this.y=y;this.z=z;this.m=matrix.clone();
            double a=m[0],b=m[1],c=m[2],d=m[3],e=m[4],f=m[5],g=m[6],h=m[7],i=m[8];
            double determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
            if(Math.abs(determinant)<1e-12 || !Double.isFinite(determinant))throw new IllegalArgumentException("Singular platform matrix");
            inverse=new double[]{e*i-f*h,c*h-b*i,b*f-c*e,f*g-d*i,a*i-c*g,c*d-a*f,d*h-e*g,b*g-a*h,a*e-b*d};
            for(int j=0;j<9;j++)inverse[j]/=determinant;
        }
        public double[] world(double a,double b,double c) {return apply(m,a,b,c,x,y,z);}
        public double[] local(double a,double b,double c) {return apply(inverse,a-x,b-y,c-z,0,0,0);}
        public double[] carryTo(Transform next,double a,double b,double c) {
            double[] local=local(a,b,c),world=next.world(local[0],local[1],local[2]);
            return new double[]{world[0]-a,world[1]-b,world[2]-c};
        }
        private static double[] apply(double[] m,double a,double b,double c,double x,double y,double z) {
            return new double[]{x+m[0]*a+m[1]*b+m[2]*c,y+m[3]*a+m[4]*b+m[5]*c,z+m[6]*a+m[7]*b+m[8]*c};
        }
    }
    /** A floor at the feet supports a rider; walking off its footprint or jumping releases it. */
    public static boolean supported(Iterable<SkyTri> triangles,double x,double y,double z,boolean onGround,double velocityY) {
        if(!onGround || velocityY>0.01)return false;
        for(SkyTri t:triangles)if(t.walkable) {
            double floor=t.heightAt(x,z);
            if(!Double.isNaN(floor) && Math.abs(floor-y)<=0.15)return true;
        }
        return false;
    }
}
