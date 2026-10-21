package dev.sohcraft.world;
import dev.sohcraft.link.Proto;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class ClimbContactTest {
    private SkyTri wall(int flags) {return new SkyTri(new float[]{0,0,0, 4,0,0, 0,4,0},0,flags);}
    @Test void climbsMarkedWallsAtFeet() {
        assertTrue(ClimbContact.touches(wall(Proto.TRI_CLIMBABLE),1,1,0.3,0.3,1.8));
    }
    @Test void stoneAndHorizontalSurfacesDoNotClimb() {
        assertFalse(ClimbContact.touches(wall(0),1,1,0.3,0.3,1.8));
        var floor=new SkyTri(new float[]{0,0,0,4,0,0,0,0,4},0,Proto.TRI_CLIMBABLE);
        assertFalse(ClimbContact.touches(floor,1,0,1,0.3,1.8));
    }
    @Test void stopsBeyondWallAndAtTop() {
        var t=wall(Proto.TRI_CLIMBABLE);
        assertFalse(ClimbContact.touches(t,1,1,0.4,0.3,1.8));
        assertFalse(ClimbContact.touches(t,1,4.1,0.3,0.3,1.8));
        assertFalse(ClimbContact.touches(t,1,-1.1,0.3,0.3,1.8));
    }
    @Test void triangleBoundsDoNotMakeAirClimbable() {
        assertFalse(ClimbContact.touches(wall(Proto.TRI_CLIMBABLE),3.5,3,0.3,0.3,1.8));
    }
    @Test void rotatedWallsAndReverseWindingWork() {
        var t=new SkyTri(new float[]{-2,0,-2, -2,4,-2, 2,0,2},0,Proto.TRI_CLIMBABLE);
        assertTrue(ClimbContact.touches(t,0.1,0.5,-0.1,0.3,1.8));
        assertFalse(ClimbContact.touches(t,1,0.5,-1,0.3,1.8));
    }
    @Test void invalidCoordinatesDoNotClimb() {
        assertFalse(ClimbContact.touches(wall(Proto.TRI_CLIMBABLE),Double.NaN,1,0.3,0.3,1.8));
    }
}
