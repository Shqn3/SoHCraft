package dev.sohcraft.combat;

import dev.sohcraft.link.SkyLink;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.ai.attributes.Attributes;

public final class SharedHealth {
    private static HealthExchange ledger = new HealthExchange();

    private static volatile HealthExchange.Snapshot snapshot = new HealthExchange.Snapshot(0, 0, 0);
    private static final ThreadLocal<ServerPlayer> nativeHealing = new ThreadLocal<>();
    private SharedHealth() {}
    public static void reset(){ledger=new HealthExchange();snapshot=new HealthExchange.Snapshot(0,0,0);}
    public static HealthExchange.Snapshot snapshot() { return snapshot; }
    /** Restrict hunger/healing changes to a player with a live, valid Zelda health owner. */
    public static boolean linked(ServerPlayer player) {
        // LivingEntity's constructor calls setHealth before Player's identity
        // and ServerPlayer's connection exist. Initial construction/respawn is
        // vanilla; synchronization starts once the connection is attached.
        if (player.connection == null) return false;
        if (!player.level().getServer().getWorldData().getLevelName().equals(dev.sohcraft.SoHCraft.WORLD_NAME)) return false;
        var state = dev.sohcraft.net.PlayerBridge.sky(player);
        return state != null && state.inGame() && state.healthSession != 0 && state.healthRevision != 0
            && Float.isFinite(state.health) && Float.isFinite(state.maxHealth)
            && state.maxHealth >= 1 && state.maxHealth <= 1024 && state.health >= 0 && state.health <= state.maxHealth;
    }
    public static boolean blocksHealing(ServerPlayer player) {
        return nativeHealing.get() != player && linked(player);
    }
    private static void applyNativeHealth(ServerPlayer player, float health) {
        var prior = nativeHealing.get();
        nativeHealing.set(player);
        try { player.setHealth(health); }
        finally { if (prior == null) nativeHealing.remove(); else nativeHealing.set(prior); }
    }
    public static void tick(MinecraftServer server) {
        if(!server.getWorldData().getLevelName().equals(dev.sohcraft.SoHCraft.WORLD_NAME))return;

        // The mirror world used to respawn immediately, losing the fatal-health
        // sample before SoH could read it. Zelda's continue flow now owns this.
        if (server.getGameRules().get(net.minecraft.world.level.gamerules.GameRules.IMMEDIATE_RESPAWN))
            server.getGameRules().set(net.minecraft.world.level.gamerules.GameRules.IMMEDIATE_RESPAWN, false, server);
        for (ServerPlayer candidate : java.util.List.copyOf(server.getPlayerList().getPlayers())) {
            ServerPlayer player = candidate;
            var state=dev.sohcraft.net.PlayerBridge.sky(player);
            if(state==null||!state.inGame()||state.healthSession==0||state.healthRevision==0)continue;
            var sky=state;
            var guest=dev.sohcraft.net.SkyNet.isHost(player)?null:dev.sohcraft.net.PlayerBridge.guest(player);
            var ledger=guest==null?SharedHealth.ledger:guest.health;
            var attribute = player.getAttribute(Attributes.MAX_HEALTH);
            if (attribute == null || !Float.isFinite(sky.maxHealth) || sky.maxHealth < 1 || sky.maxHealth > 1024) continue;
            ledger.observe(player, player.getHealth(), sky.healthSession);
            // Wait until Zelda has seen the fatal Minecraft hit and restored
            // its health before respawning. Old positive snapshots cannot
            // cancel an unseen fatal hit. Native deaths are already excluded
            // from the ledger and use the same continue/respawn handoff.
            if (player.isDeadOrDying() && sky.health > 0
                && Math.abs(sky.healthDeltaBaseline-ledger.snapshot().delta()) < 1.0E-6) {
                // Use the vanilla respawn handler: creating the player alone
                // leaves its connection/input attached to the dead object and
                // fails to reset the connection's load/death state.
                var connection = player.connection;
                connection.handleClientCommand(new net.minecraft.network.protocol.game.ServerboundClientCommandPacket(
                    net.minecraft.network.protocol.game.ServerboundClientCommandPacket.Action.PERFORM_RESPAWN));
                player = connection.player;
                attribute = player.getAttribute(Attributes.MAX_HEALTH);
            }
            float health = ledger.reconcile(player, player.getHealth(), sky.maxHealth,
                sky.healthSession, sky.healthRevision, sky.health, sky.healthDeltaBaseline);
            attribute.setBaseValue(sky.maxHealth);
            if (Math.abs(player.getHealth() - health) > 1.0E-5F) {
                applyNativeHealth(player, health);
                if (health <= 0 && !player.isRemoved()) player.die(player.damageSources().generic());
            }
            if(guest==null)snapshot = ledger.snapshot();
            else if(net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking.canSend(player,dev.sohcraft.net.BridgePackets.Health.TYPE))
                net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking.send(player,new dev.sohcraft.net.BridgePackets.Health(ledger.snapshot()));
        }
    }
}
