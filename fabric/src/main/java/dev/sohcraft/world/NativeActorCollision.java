package dev.sohcraft.world;

import dev.sohcraft.link.SkyLink;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;

/** Shared client/server player collision against active native OC elements. */
public final class NativeActorCollision {
    private NativeActorCollision() {}
    public static BodyCollision.Box box(AABB b) { return new BodyCollision.Box(b.minX,b.minY,b.minZ,b.maxX,b.maxY,b.maxZ); }
    public static List<BodyCollision.Cylinder> bodies() {
        var records=new ArrayList<SkyLink.ActorBody>();
        var bodies=new ArrayList<BodyCollision.Cylinder>();
        if(SkyLink.readActorBodies(records)) for(var b:records) {
            var cylinder=new BodyCollision.Cylinder(b.x(),b.y(),b.z(),b.radius(),b.height());
            if(cylinder.valid()) bodies.add(cylinder);
        }
        return bodies;
    }
    public static Vec3 clip(Entity entity,Vec3 movement) {
        double[] m=BodyCollision.clip(bodies(),box(entity.getBoundingBox()),movement.x,movement.y,movement.z);
        return new Vec3(m[0],m[1],m[2]);
    }
}
