package dev.sohcraft.client;

import dev.sohcraft.SoHCraft;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.TitleScreen;
import net.minecraft.client.gui.screens.ConnectScreen;
import net.minecraft.core.registries.Registries;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.world.Difficulty;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.LevelSettings;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.levelgen.WorldOptions;
import net.minecraft.world.level.levelgen.presets.WorldPreset;

/** Opens (or creates) the void "mirror" world automatically once SoH is connected. */
public final class MirrorWorld {
	private static final ResourceKey<WorldPreset> PRESET =
		ResourceKey.create(Registries.WORLD_PRESET, Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID, "mirror"));
	private static boolean attempted,configured;
	private static boolean worldChangePending, changingWorld;
	private static @org.jspecify.annotations.Nullable ConnectScreen connecting;
	private static long lastLog;
	// /join: a friend's world for this session (the e4mc link their "Open to LAN" shows); null: our own.
	private static @org.jspecify.annotations.Nullable String sessionJoin;
	// Shown in chat once the player is in a world again (why they're back in their own, ...).
	private static @org.jspecify.annotations.Nullable String pendingNote;

	private MirrorWorld() {
	}

	/**
	 * The address in config/sohcraft.properties ({@code join=abc-def.e4mc.link}), if any. Written
	 * with the template below the first time, so there's something to fill in.
	 */
	private static @org.jspecify.annotations.Nullable String joinAddress(Minecraft minecraft) {
		java.nio.file.Path file = minecraft.gameDirectory.toPath().resolve("config").resolve("sohcraft.properties");
		java.util.Properties props = new java.util.Properties();
		try {
			if (!java.nio.file.Files.exists(file)) {
				java.nio.file.Files.createDirectories(file.getParent());
				java.nio.file.Files.writeString(file, """
					# SoHCraft
					# To play in a friend's world instead of your own: put their address after join=
					# (the link e4mc shows them when they open their world to LAN), then restart Minecraft.
					join=
					""");
			}
			try (var in = java.nio.file.Files.newBufferedReader(file)) {
				props.load(in);
			}
		} catch (java.io.IOException e) {
			SoHCraft.LOG.warn("SoHCraft: couldn't read {}", file, e);
			return null;
		}
		String join = props.getProperty("join", "").trim();
		return join.isEmpty() ? null : join;
	}

	/** /join: leave this world and play in a friend's (their e4mc link, or any server address). */
	public static void joinFriend(Minecraft minecraft, String link) {
		// People paste all sorts: "https://abc-def.e4mc.link/", " abc-def.e4mc.link ".
		String address;
        try{address=dev.sohcraft.net.JoinAddress.normalize(link);}
        catch(IllegalArgumentException e){minecraft.gui.hud.getChat().addClientSystemMessage(net.minecraft.network.chat.Component.literal(e.getMessage()));return;}
        configured=true;
		if (address.isEmpty()) {
			return;
		}
		SoHCraft.LOG.info("SoHCraft: /join {}", address);
		sessionJoin = address;
		// Minecraft.execute runs immediately on the render thread. Chat still has
		// to finish its Enter handler, including closing the old screen.
		worldChangePending = true;
	}

	/** The friend's world we're in (the address we joined), or null in our own. */
	public static @org.jspecify.annotations.Nullable String friendAddress(Minecraft minecraft) {
		if (sessionJoin != null) {
			return sessionJoin;
		}
		var server = minecraft.isLocalServer() ? null : minecraft.getCurrentServer();
		return server != null ? server.ip : null;
	}

	/** /leave: back to our own world. */
	public static void leaveFriend(Minecraft minecraft) {
		if (friendAddress(minecraft) == null) {
			minecraft.gui.hud.getChat().addClientSystemMessage(net.minecraft.network.chat.Component.literal("You're already in your own world."));
			return;
		}
		SoHCraft.LOG.info("SoHCraft: /leave {}", sessionJoin);
		sessionJoin = null;
        configured=true;
		pendingNote = "Back in your own world.";
		worldChangePending = true;
	}

	private static void leaveWorld(Minecraft minecraft) {
		attempted = false;
		connecting = null;
		InputBridge.releaseAll();
		minecraft.disconnectFromWorld(net.minecraft.client.multiplayer.ClientLevel.DEFAULT_QUIT_MESSAGE);
		minecraft.gui.setScreen(new TitleScreen());  // openWhenReady takes it from the title screen
	}

	/** Every client tick: a note for the player once they're in a world again. */
	public static void tick(Minecraft minecraft) {
		if (pendingNote != null && minecraft.player != null) {
			minecraft.gui.hud.getChat().addClientSystemMessage(net.minecraft.network.chat.Component.literal(pendingNote));
			pendingNote = null;
		}
	}

	public static void openWhenReady(Minecraft minecraft) {
		if (changingWorld) return;
		if (worldChangePending) {
			worldChangePending = false;
			changingWorld = true;
			try { leaveWorld(minecraft); }
			finally { changingWorld = false; }
			return;
		}
		if (minecraft.level != null) connecting = null;
		// ConnectScreen owns login ticking. A late screen-close callback can
		// replace it with TitleScreen while DNS/e4mc is still connecting; keeping
		// attempted=true then strands a healthy connection forever.
		if (connecting != null && minecraft.level == null && minecraft.gui.screen() instanceof TitleScreen) {
			if (((dev.sohcraft.client.mixin.ConnectScreenAccess) connecting).sohcraft$aborted()) {
				pendingNote = "Connection cancelled. You're back in your own world.";
				sessionJoin = null;
				configured = true;
				attempted = false;
				connecting = null;
			} else {
				SoHCraft.LOG.warn("SoHCraft: restoring displaced connection screen for {}", sessionJoin);
				minecraft.gui.setScreen(connecting);
				return;
			}
		}
		// Couldn't reach a friend's world, or it closed under us: back to our own, and say why.
        if (minecraft.gui.screen() instanceof net.minecraft.client.gui.screens.DisconnectedScreen disconnected && minecraft.level == null) {
			pendingNote = sessionJoin != null
				? "Couldn't stay in " + sessionJoin + " (check the link, and that your friend's world is still open to LAN). You're back in your own world."
                : "Disconnected. You're back in your own world.";
            pendingNote += " " + disconnected.getNarrationMessage().getString();
			SoHCraft.LOG.info("SoHCraft: disconnected; back to the mirror world");
			sessionJoin = null;
        configured=true;
			attempted = false;
			connecting = null;
			minecraft.gui.setScreen(new TitleScreen());
			return;
		}
		if (attempted && minecraft.level == null && minecraft.gui.screen() != null && System.currentTimeMillis() - lastLog > 5000) {
			lastLog = System.currentTimeMillis();
			SoHCraft.LOG.info("SoHCraft: still not in the mirror world; current screen {}", minecraft.gui.screen().getClass().getName());
		}
		if (attempted || minecraft.level != null || minecraft.gui.overlay() != null) {
			return;
		}
		// Wait for the menu to settle on the title screen; skip any first-launch prompts in front of it.
		if (!(minecraft.gui.screen() instanceof TitleScreen)) {
			if (minecraft.gui.screen() != null && System.currentTimeMillis() - lastLog > 5000) {
				lastLog = System.currentTimeMillis();
				SoHCraft.LOG.info("SoHCraft: waiting on screen {} before opening the mirror world", minecraft.gui.screen().getClass().getName());
			}
			if (minecraft.gui.screen() == null || minecraft.gui.screen().getClass().getName().contains("Onboarding")) {
				minecraft.gui.setScreen(new TitleScreen());
			}
			return;
		}
		TitleScreen title = (TitleScreen) minecraft.gui.screen();
		attempted = true;
		// Multiplayer: join a friend's world (their e4mc link, or any server address) instead.
		if(!configured){configured=true;String saved=joinAddress(minecraft);
            if(saved!=null)try{sessionJoin=dev.sohcraft.net.JoinAddress.normalize(saved);}catch(IllegalArgumentException e){pendingNote=e.getMessage();}
        }
        String join = sessionJoin;
		if (join != null) {
			SoHCraft.LOG.info("SoHCraft: joining {}", join);
			pendingNote = "Joined " + join + ". Type /leave to go back to your own world.";
			net.minecraft.client.gui.screens.ConnectScreen.startConnecting(title, minecraft, net.minecraft.client.multiplayer.resolver.ServerAddress.parseString(join),
				new net.minecraft.client.multiplayer.ServerData("SoHCraft", join, net.minecraft.client.multiplayer.ServerData.Type.OTHER), false, null);
			return;
		}
		if (minecraft.getLevelSource().levelExists(SoHCraft.WORLD_NAME)) {
			SoHCraft.LOG.info("SoHCraft: opening mirror world");
			minecraft.createWorldOpenFlows().openWorld(SoHCraft.WORLD_NAME, () -> minecraft.gui.setScreen(title));
			return;
		}
		SoHCraft.LOG.info("SoHCraft: creating mirror world");
		LevelSettings settings = new LevelSettings(
			SoHCraft.WORLD_NAME,
			GameType.SURVIVAL,
			new LevelSettings.DifficultySettings(Difficulty.NORMAL, false, false),
			true,
			WorldDataConfiguration.DEFAULT
		);
		minecraft.createWorldOpenFlows().createFreshLevel(
			SoHCraft.WORLD_NAME,
			settings,
			new WorldOptions(0L, false, false),
			registries -> registries.lookupOrThrow(Registries.WORLD_PRESET).getOrThrow(PRESET).value().createWorldDimensions(),
			title
		);
	}

	/** Retain the original login screen, including its live connection and cancellation state. */
	public static void connectionStarted(net.minecraft.client.gui.screens.ConnectScreen screen) {
		if (sessionJoin != null && attempted) connecting = screen;
	}
}
