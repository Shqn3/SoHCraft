package dev.sohcraft.mixin;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.combat.SkyCombat;
import dev.sohcraft.combat.SoHActorEntity;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.entity.Entity;
import net.minecraft.server.level.ServerPlayer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ServerPlayer.class)
public abstract class ServerPlayerMixin {
	/** Critical hits on a SoH actor are flagged so SoH can play them up. */
	@Inject(method = "crit", at = @At("HEAD"))
	private void sohcraft$critSoH(Entity entity, CallbackInfo ci) {
        if (entity instanceof SoHActorEntity proxy && proxy.ownedBy((ServerPlayer)(Object)this)) {
			proxy.markCritical();
		}
	}

	/** Dying in Minecraft is dying in SoH: the host's through the link, a guest's through theirs. */
	@Inject(method = "die", at = @At("HEAD"))
	private void sohcraft$diesInSoH(DamageSource source, CallbackInfo ci) {
		ServerPlayer self = (ServerPlayer) (Object) this;
		int attacker = SkyCombat.attackerFormId(source);
		if (!dev.sohcraft.net.SkyNet.isHost(self)) {
			if (net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking.canSend(self, dev.sohcraft.net.SkyNet.Died.TYPE)) {
				net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking.send(self, new dev.sohcraft.net.SkyNet.Died(attacker));
			}
			SoHCraft.LOG.info("SoHCraft: guest {} died ({}); telling their SoH", self.getPlainTextName(), source.getMsgId());
			return;
		}
		if (SkyLink.active()) {
			SkyLink.pushEvent(Proto.EV_PLAYER_DIED, attacker, 0, 0, 0, 0, 0);
			SoHCraft.LOG.info("SoHCraft: player died ({}); telling SoH", source.getMsgId());
		}
	}
}
