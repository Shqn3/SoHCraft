package dev.sohcraft.mixin;

import dev.sohcraft.link.SkyLink;
import dev.sohcraft.net.SkyNet;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Pose;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.objectweb.asm.Opcodes;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Keep the replacement body low for Zelda's native crawlspace traversal. */
@Mixin(Player.class)
public abstract class PlayerNativePoseMixin {
    @Inject(method="isPushedByFluid",at=@At("HEAD"),cancellable=true)
    private void sohcraft$ironCurrent(CallbackInfoReturnable<Boolean> ci) {
        if(dev.sohcraft.player.ZeldaBoots.equipped((Player)(Object)this)==dev.sohcraft.player.BootsMotion.IRON)
            ci.setReturnValue(false);
    }
    @Unique private boolean sohcraft$wasRiding,sohcraft$previousNoPhysics;
    @Inject(method="tick",at=@At("HEAD"))
    private void sohcraft$ageScale(CallbackInfo info) {
        Player player=(Player)(Object)this;
        dev.sohcraft.player.LinkPlayerScale.sync(player);
    }
    // Vanilla resets noPhysics at the start of Player.tick. Apply the native
    // riding override after that assignment so packet collision sees it too.
    @Inject(method="tick",at=@At(value="FIELD",target="Lnet/minecraft/world/entity/player/Player;noPhysics:Z",opcode=Opcodes.PUTFIELD,shift=At.Shift.AFTER))
    private void sohcraft$riderCollision(CallbackInfo info) {
        Player player=(Player)(Object)this;
        var sky=dev.sohcraft.net.PlayerBridge.sky(player);
        boolean riding=sky!=null&&sky.inGame()&&!sky.loading()&&sky.nativeMotion();
        if(riding&&!sohcraft$wasRiding)sohcraft$previousNoPhysics=player.noPhysics;
        if(riding)player.noPhysics=true;
        else if(sohcraft$wasRiding)player.noPhysics=sohcraft$previousNoPhysics;
        sohcraft$wasRiding=riding;
    }
    @Inject(method="tick",at=@At("TAIL"))
    private void sohcraft$equipment(CallbackInfo info) {
        Player player=(Player)(Object)this;
        var inventory=dev.sohcraft.net.PlayerBridge.inventory(player);
        if(inventory==null)return;
        var sky=dev.sohcraft.net.PlayerBridge.sky(player);if(sky==null||!sky.inGame()||sky.loading()||sky.nativePlayer())return;
        int tunic=(inventory.equipment()>>>24)&15;
        if(tunic==3)player.setAirSupply(player.getMaxAirSupply());
    }
    @Inject(method="updatePlayerPose",at=@At("RETURN"))
    private void sohcraft$nativePose(CallbackInfo info) {
        Player player=(Player)(Object)this;
        var sky=dev.sohcraft.net.PlayerBridge.sky(player);
        if (sky!=null && sky.inGame() && !sky.loading() && sky.nativePlayer())
            player.setPose(sky.nativeCrawling() ? Pose.SWIMMING : sky.nativeVaulting() ? Pose.CROUCHING : Pose.STANDING);
    }
}
