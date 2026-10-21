package dev.sohcraft.mixin;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.world.SkyCollision;
import net.minecraft.world.entity.Mob;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** Scene loading must not let a spawned mob fall through temporarily absent terrain. */
@Mixin(Mob.class)
public abstract class MobTerrainMixin {
    @Unique private final SkyLink.SkyState sohcraft$terrainState=new SkyLink.SkyState();
    @Inject(method="tick",at=@At("HEAD"),cancellable=true)
    private void sohcraft$waitForTerrain(CallbackInfo ci) {
        if(!SkyLink.active() || !SkyLink.readSkyState(sohcraft$terrainState))return;
        Mob mob=(Mob)(Object)this;
        if(!sohcraft$terrainState.inGame() || sohcraft$terrainState.loading()
            || !SkyCollision.itemTerrainReady(sohcraft$terrainState.collisionEpoch,mob.getBlockX(),mob.getBlockY(),mob.getBlockZ()))ci.cancel();
    }
}
