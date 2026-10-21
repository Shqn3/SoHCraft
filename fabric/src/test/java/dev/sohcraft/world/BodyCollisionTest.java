package dev.sohcraft.world;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
import java.util.List;
import dev.sohcraft.world.BodyCollision.Box;
import dev.sohcraft.world.BodyCollision.Cylinder;

class BodyCollisionTest {
	private final Box steve=new Box(-0.3,0,-0.3,0.3,1.8,0.3);
	private final Cylinder npc=new Cylinder(0,0,3,0.5,2);
	@Test void cannotTunnelThroughNpcAtHighSpeed() {var m=BodyCollision.clip(List.of(npc),steve,0,0,100);assertEquals(2.2,m[2],2e-7);}
	@Test void enemyBodyStopsSteveFromBothSides() {
		assertEquals(2.2,BodyCollision.clip(List.of(npc),steve,0,0,3)[2],2e-7);
		assertEquals(-1.2,BodyCollision.clip(List.of(npc),steve.move(0,0,5),0,0,-4)[2],2e-7);
	}
	@Test void slidesAlongActorInsteadOfStoppingParallelMotion() {
		var m=BodyCollision.clip(List.of(npc),steve.move(0,0,2.2),0.1,0,0.2);
		assertEquals(0.1,m[0],1e-8);assertEquals(0,m[2],1e-8);
	}
	@Test void jumpAboveBodyPassesAndCanLandOnHead() {
		assertEquals(5,BodyCollision.clip(List.of(npc),steve.move(0,2.1,0),0,0,5)[2],1e-8);
		assertEquals(-0.1,BodyCollision.clip(List.of(npc),steve.move(0,2.1,3),0,-1,0)[1],1e-8);
	}
	@Test void nearestBodyWinsRegardlessOfTableOrder() {
		var far=npc.move(0,0,10);
		assertEquals(2.2,BodyCollision.clip(List.of(far,npc),steve,0,0,100)[2],2e-7);
	}
	@Test void movingNpcOffersShortestClearExitAndAlternatives() {
		var body=npc.move(0,0,-2.6);var exits=BodyCollision.exits(steve,body);
		assertEquals(5,exits.length);assertEquals(-0.401,exits[0][2],1e-8);
		for(var move:exits) assertFalse(body.overlaps(steve.move(move[0],move[1],move[2])));
	}
	@Test void absentDeadRemovedOrInvalidBodiesDoNotBlock() {
		assertArrayEquals(new double[]{1,2,3},BodyCollision.clip(List.of(),steve,1,2,3));
		var bad=new Cylinder(0,0,0,Double.NaN,1);
		assertArrayEquals(new double[]{1,2,3},BodyCollision.clip(List.of(bad),steve,1,2,3));
		assertEquals(0,BodyCollision.exits(steve,npc).length);
		var scene=steve.move(45056,3,10240);
		assertArrayEquals(new double[]{0.03,0,-0.015},BodyCollision.clip(List.of(),scene,0.03,0,-0.015));
		var far=new Cylinder(45060,3,10240,1.125,4.25);
		assertArrayEquals(new double[]{0.03,0,-0.015},BodyCollision.clip(List.of(far),scene,0.03,0,-0.015));
	}
    @Test void clubMoblinHasNoInvisibleSquareCorners() {
        var club=new Cylinder(0,0,0,45.0/40,170.0/40);
        var link=steve.move(1.2,0,1.2);
        assertFalse(club.overlaps(link));
        assertEquals(0,BodyCollision.exits(link,club).length);
        assertArrayEquals(new double[]{0.5,0,0},BodyCollision.clip(List.of(club),link,0.5,0,0),2e-7);
    }
    @Test void canWalkPastClubMoblinInSidePassageWithoutShrinkingItsBody() {
        var club=new Cylinder(0,0,0,45.0/40,170.0/40);
        var path=steve.move((45.0+12+1)/40,0,-5);
        var move=BodyCollision.clip(List.of(club),path,0,0,10);
        assertEquals(10,move[2],2e-7);
        // Walking into his real body still stops at the native radius sum.
        assertEquals(5-(45.0+12)/40,BodyCollision.clip(List.of(club),steve.move(0,0,-5),0,0,10)[2],2e-7);
    }
    @Test void separateJointBodiesLeaveTheirNativeGapOpen() {
        var left=new Cylinder(-1.5,0,0,0.5,2);
        var right=new Cylinder(1.5,0,0,0.5,2);
        assertEquals(10,BodyCollision.clip(List.of(left,right),steve.move(0,0,-5),0,0,10)[2],2e-7);
    }
    @Test void diagonalImpactSlidesOutsideRoundBody() {
        var b=new Cylinder(0,0,0,1.125,4.25);
        var box=steve.move(-3,0,0.8);
        var move=BodyCollision.clip(List.of(b),box,5,0,0);
        assertFalse(b.overlaps(box.move(move[0],move[1],move[2])));
        assertTrue(move[2]>0,"round body permits tangent sliding around its side");
    }
    @Test void childAndAdultUseTheirActualScaledFootprints() {
        var club=new Cylinder(0,0,0,1.125,4.25);
        for(double height:new double[]{1.1,1.7}) {
            double radius=0.3*height/1.8;
            var player=new Box(-radius,0,-5-radius,radius,height,-5+radius);
            assertEquals(5-1.125-radius,BodyCollision.clip(List.of(club),player,0,0,10)[2],2e-7);
        }
    }
    @Test void canLeaveExistingOverlapButCannotMoveFurtherIntoActor() {
        var body=new Cylinder(0,0,0,1,2);
        var box=steve.move(0,0,-1.1);
        assertEquals(-0.5,BodyCollision.clip(List.of(body),box,0,0,-0.5)[2],2e-7);
        assertEquals(0,BodyCollision.clip(List.of(body),box,0,0,0.5)[2],2e-7);
    }
}
