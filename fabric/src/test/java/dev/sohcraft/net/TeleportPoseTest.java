package dev.sohcraft.net;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
class TeleportPoseTest {
    @Test void distantScenesAndNegativeDungeonHeights(){
        assertTrue(new TeleportPose(1,-1,500003,-920,500000,180,-89).valid());
    }
    @Test void inactiveSessionIsRejected(){assertFalse(new TeleportPose(0,1,0,20,0,0,0).valid());}
    @Test void nonfiniteAndOutsideMinecraftBoundsAreRejected(){
        for(double x:new double[]{Double.NaN,Double.POSITIVE_INFINITY,Double.NEGATIVE_INFINITY,3.0E7,-3.0E7}){
            assertFalse(new TeleportPose(1,1,x,20,0,0,0).valid());
            assertFalse(new TeleportPose(1,1,0,x,0,0,0).valid());
            assertFalse(new TeleportPose(1,1,0,20,x,0,0).valid());
        }
    }
    @Test void invalidCameraAnglesAreRejected(){
        assertFalse(new TeleportPose(1,1,0,20,0,Float.NaN,0).valid());
        assertFalse(new TeleportPose(1,1,0,20,0,0,Float.NaN).valid());
        assertFalse(new TeleportPose(1,1,0,20,0,0,91).valid());
        assertFalse(new TeleportPose(1,1,0,20,0,0,-91).valid());
    }
}
