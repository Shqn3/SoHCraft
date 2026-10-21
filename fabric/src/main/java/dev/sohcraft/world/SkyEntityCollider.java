package dev.sohcraft.world;

import java.util.ArrayList;
import java.util.List;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;

/** Resolves entity movement against the exact terrain shared by SoH and Minecraft. */
public final class SkyEntityCollider {
	private SkyEntityCollider() {
	}

    /** Native floor support under the proposed feet, including small slopes/steps. */
    public static boolean supports(AABB below) {
        List<SkyTri> tris=new ArrayList<>();
        SkyCollision.trianglesNear(below.inflate(0.16),tris);
        double x=(below.minX+below.maxX)*0.5,z=(below.minZ+below.maxZ)*0.5;
        double floor=TriCollider.groundAt(tris,x,below.maxY,z,1e-4);
        return !Double.isNaN(floor) && floor>=below.minY-1e-4 && floor<=below.maxY+1e-4;
    }

	public static Vec3 collide(Entity entity, Vec3 move) {
		AABB box = entity.getBoundingBox();
		double step = entity.maxUpStep();
		List<SkyTri> tris = new ArrayList<>();
		SkyCollision.trianglesNear(box.expandTowards(move).inflate(1.0, 1.0 + step, 1.0), tris);
		if (tris.isEmpty()) {
			return move;
		}
		double[] r = TriCollider.resolve(
			tris, (box.minX + box.maxX) * 0.5, box.minY, (box.minZ + box.maxZ) * 0.5,
			box.getXsize() * 0.5, box.getYsize(), step, entity.onGround(), move.x, move.y, move.z
		);
		if (r[0] == move.x && r[1] == move.y && r[2] == move.z) {
			return move;
		}
		// Terrain can push an entity toward a placed Minecraft block; retain that collision too.
		return Entity.collideBoundingBox(entity, new Vec3(r[0], r[1], r[2]), box, entity.level(), List.of());
	}
}
