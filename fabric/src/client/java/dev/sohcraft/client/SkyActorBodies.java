package dev.sohcraft.client;

import dev.sohcraft.world.BodyCollision;
import java.util.List;
import dev.sohcraft.world.NativeActorCollision;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;

/** Uses the current native actor table even before network proxy entities arrive. */
final class SkyActorBodies {
	static Vec3 clip(LocalPlayer player,Vec3 movement) {
		return NativeActorCollision.clip(player,movement);
	}
	static void push(Minecraft minecraft) {
		var player=minecraft.player;var host=SkyClient.sky();
		if(player==null || !SkyClient.linked() || player.noPhysics || host.loading() || host.menuOpen() || host.nativePlayer()) return;
		for(var body:NativeActorCollision.bodies()) {
			var bounds=NativeActorCollision.box(player.getBoundingBox());
			for(double[] exit:BodyCollision.exits(bounds,body)) {
				Vec3 requested=new Vec3(exit[0],exit[1],exit[2]);
				Vec3 movement=Entity.collideBoundingBox(player,requested,player.getBoundingBox(),player.level(),List.of());
				movement=dev.sohcraft.world.SkyEntityCollider.collide(player,movement);
				if(!body.overlaps(bounds.move(movement.x,movement.y,movement.z))) {player.move(MoverType.SELF,movement);break;}
			}
		}
	}
}
