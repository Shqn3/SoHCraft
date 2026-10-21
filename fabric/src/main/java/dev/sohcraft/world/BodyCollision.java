package dev.sohcraft.world;

import java.util.Arrays;
import java.util.Comparator;
import java.util.List;

/** Zelda OC collision uses circular horizontal footprints, including sphere/cylinder pairs. */
public final class BodyCollision {
    private static final double EPS = 1e-7;
    public record Box(double minX,double minY,double minZ,double maxX,double maxY,double maxZ) {
        public boolean valid() { return Double.isFinite(minX+minY+minZ+maxX+maxY+maxZ) && minX<maxX && minY<maxY && minZ<maxZ; }
        public Box move(double x,double y,double z) { return new Box(minX+x,minY+y,minZ+z,maxX+x,maxY+y,maxZ+z); }
        double x() { return (minX+maxX)*0.5; }
        double z() { return (minZ+maxZ)*0.5; }
        double radius() { return Math.max(maxX-minX,maxZ-minZ)*0.5; }
    }
    public record Cylinder(double x,double y,double z,double radius,double height) {
        public boolean valid() { return Double.isFinite(x+y+z+radius+height) && radius>0 && height>0; }
        public Cylinder move(double dx,double dy,double dz) { return new Cylinder(x+dx,y+dy,z+dz,radius,height); }
        public boolean overlaps(Box box) {
            return valid() && box.valid() && box.maxY>y+EPS && box.minY<y+height-EPS &&
                Math.hypot(box.x()-x,box.z()-z)<radius+box.radius()-EPS;
        }
    }
    private BodyCollision() {}
    private static double vertical(List<Cylinder> bodies,Box box,double move) {
        for(var b:bodies) {
            if(!b.valid() || Math.hypot(box.x()-b.x,box.z()-b.z)>=b.radius+box.radius()-EPS) continue;
            if(move>0 && box.maxY<=b.y+EPS) move=Math.min(move,Math.max(0,b.y-box.maxY));
            else if(move<0 && box.minY>=b.y+b.height-EPS) move=Math.max(move,Math.min(0,b.y+b.height-box.minY));
        }
        return move;
    }
    public static double[] clip(List<Cylinder> bodies,Box box,double x,double y,double z) {
        if(bodies.isEmpty() || !box.valid() || !Double.isFinite(x+y+z)) return new double[]{x,y,z};
        y=vertical(bodies,box,y);box=box.move(0,y,0);
        double px=box.x(),pz=box.z(),dx=x,dz=z,ox=px,oz=pz;
        // Sweep to the earliest circle contact, then project remaining movement onto its tangent.
        // Recheck all bodies after sliding so a second NPC cannot be tunneled through.
        for(int pass=0;pass<8 && dx*dx+dz*dz>EPS*EPS;pass++) {
            double earliest=2,nx=0,nz=0;
            for(var b:bodies) {
                if(!b.valid() || box.maxY<=b.y+EPS || box.minY>=b.y+b.height-EPS) continue;
                double qx=px-b.x,qz=pz-b.z,r=box.radius()+b.radius;
                double a=dx*dx+dz*dz,dot=qx*dx+qz*dz,c=qx*qx+qz*qz-r*r;
                if(dot>=-EPS) continue;
                double disc=dot*dot-a*c;
                if(disc<0) continue;
                double t=c<=EPS?0:(-dot-Math.sqrt(disc))/a;
                if(t<0 || t>1 || t>=earliest) continue;
                double cx=qx+t*dx,cz=qz+t*dz,len=Math.hypot(cx,cz);
                if(len<EPS) continue;
                earliest=t;nx=cx/len;nz=cz/len;
            }
            // Preserve unblocked deltas exactly even at large scene-slot coordinates.
            if(earliest>1) {if(pass==0)return new double[]{x,y,z};px+=dx;pz+=dz;dx=dz=0;break;}
            double safe=Math.max(0,earliest-EPS/Math.hypot(dx,dz));
            px+=dx*safe;pz+=dz*safe;
            dx*=1-safe;dz*=1-safe;
            double inward=dx*nx+dz*nz;
            if(inward<0) {dx-=inward*nx;dz-=inward*nz;}
        }
        return new double[]{px-ox,y,pz-oz};
    }
    /** Radial exit first; cardinal alternatives let terrain reject a push into a wall. */
    public static double[][] exits(Box box,Cylinder body) {
        if(!body.overlaps(box)) return new double[0][];
        double qx=box.x()-body.x,qz=box.z()-body.z,r=box.radius()+body.radius+0.001;
        double len=Math.hypot(qx,qz),nx=len>EPS?qx/len:0,nz=len>EPS?qz/len:-1;
        double sx=Math.sqrt(Math.max(0,r*r-qz*qz)),sz=Math.sqrt(Math.max(0,r*r-qx*qx));
        double[][] moves={{nx*(r-len),0,nz*(r-len)}, {-sx-qx,0,0}, {sx-qx,0,0}, {0,0,-sz-qz}, {0,0,sz-qz}};
        Arrays.sort(moves,Comparator.comparingDouble(p->Math.hypot(p[0],p[2])));
        return moves;
    }
}
