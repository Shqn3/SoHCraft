package dev.sohcraft.world;
import java.util.List;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
class PlatformMotionTest {
    private static final double[] IDENTITY={1,0,0,0,1,0,0,0,1};
    private PlatformMotion.Transform at(double x,double y,double z) {return new PlatformMotion.Transform(x,y,z,IDENTITY);}
    private List<SkyTri> floor(PlatformMotion.Transform t) {
        double[] a=t.world(-2,0,-2),b=t.world(2,0,-2),c=t.world(2,0,2),d=t.world(-2,0,2);
        return List.of(tri(a,b,c),tri(a,c,d));
    }
    private SkyTri tri(double[] a,double[] b,double[] c) {return new SkyTri(new double[]{a[0],a[1],a[2],b[0],b[1],b[2],c[0],c[1],c[2]},0,0);}
    @Test void ascendingDescendingAndHorizontalCarry() {
        var old=at(120000,20,90000);
        assertArrayEquals(new double[]{0.25,0.4,-0.3},old.carryTo(at(120000.25,20.4,89999.7),120001,20,90001),1e-9);
        assertArrayEquals(new double[]{0,-0.8,0},old.carryTo(at(120000,19.2,90000),120001,20,90001),1e-9);
    }
    @Test void rotatingPlatformCarriesRelativeFootPosition() {
        var rotate=new PlatformMotion.Transform(10,20,30,new double[]{0,0,1,0,1,0,-1,0,0});
        assertArrayEquals(new double[]{-1,0,-1},at(10,20,30).carryTo(rotate,11,20,30),1e-9);
    }
    @Test void scaleAndWalkingChangeTheRidersLocalAnchor() {
        var old=new PlatformMotion.Transform(10,20,30,new double[]{2,0,0,0,3,0,0,0,4});
        var next=new PlatformMotion.Transform(11,21,31,new double[]{4,0,0,0,6,0,0,0,8});
        assertArrayEquals(new double[]{3,1,5},old.carryTo(next,12,20,34),1e-9);
        assertArrayEquals(new double[]{4,1,5},old.carryTo(next,13,20,34),1e-9);
    }
    @Test void affineRotationAndScaleRoundTrip() {
        var t=new PlatformMotion.Transform(123456.25,25.5,-98765.75,new double[]{0.7,-0.2,0.4,0.3,1.2,-0.1,-0.5,0.4,0.9});
        double[] world=t.world(2,-3,4);
        assertArrayEquals(new double[]{2,-3,4},t.local(world[0],world[1],world[2]),1e-9);
    }
    @Test void childAndAdultStandingSupportAndRelease() {
        var floor=floor(at(45056,20,10000));
        assertTrue(PlatformMotion.supported(floor,45056,20,10000,true,0));
        assertTrue(PlatformMotion.supported(floor,45057.9,20,10000,true,-0.0784));
        assertFalse(PlatformMotion.supported(floor,45058.01,20,10000,true,0));
        assertFalse(PlatformMotion.supported(floor,45056,20,10000,false,0));
        assertFalse(PlatformMotion.supported(floor,45056,20,10000,true,0.42));
        assertFalse(PlatformMotion.supported(floor,45056,20.5,10000,true,0));
    }
    @Test void bothAgesLandOnCurrentElevatorGeometry() {
        var floor=floor(at(0,3,0));
        for(double[] body:List.of(new double[]{0.2,1.1},new double[]{0.3,1.8})) {
            double[] result=TriCollider.resolve(floor,0,3.4,0,body[0],body[1],0.6,false,0,-0.6,0);
            assertEquals(-0.4,result[1],1e-6);
        }
    }
    @Test void continuousCarryNeverAccumulatesHeightDrift() {
        double x=100001,y=20,z=90001;
        var old=at(100000,20,90000);
        for(int tick=1;tick<=500;tick++) {
            double height=20+Math.sin(tick*0.1)*3;
            var next=at(100000+tick*0.02,height,90000);
            double[] delta=old.carryTo(next,x,y,z);x+=delta[0];y+=delta[1];z+=delta[2];
            assertEquals(height,y,1e-9);assertEquals(100001+tick*0.02,x,1e-9);assertTrue(PlatformMotion.supported(floor(next),x,y,z,true,0));old=next;
        }
    }
    @Test void invalidTransformsAreRejected() {
        assertThrows(IllegalArgumentException.class,()->new PlatformMotion.Transform(0,0,0,new double[9]));
        assertThrows(IllegalArgumentException.class,()->at(Double.NaN,0,0));
        assertThrows(IllegalArgumentException.class,()->new PlatformMotion.Transform(0,0,0,new double[]{1,0,0,0,1,0,0,0,Double.POSITIVE_INFINITY}));
    }
}
