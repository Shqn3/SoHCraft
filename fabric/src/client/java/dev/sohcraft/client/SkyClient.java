package dev.sohcraft.client;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.client.render.WorldExporter;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import dev.sohcraft.math.ViewModelAngles;
import dev.sohcraft.world.SkyCollision;
import dev.sohcraft.world.TriCollider;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.entity.Pose;
import org.lwjgl.sdl.SDLVideo;

/**
 * Per-frame glue between the Minecraft client and SoH. Everything here runs on the render
 * thread, called from MinecraftMixin.
 */
public final class SkyClient {
	private static final boolean SHOW_WINDOW = Boolean.getBoolean("sohcraft.showWindow");
	// Started by SoH (SoHCraft's bundled instance passes -Dsohcraft.startHidden=true): no window and
	// no title-screen music from the first frame, even while SoH is paused (Alt-Tabbed) and the
	// two haven't linked up yet. Otherwise the window only goes once SoH is there.
	private static final boolean START_HIDDEN = Boolean.getBoolean("sohcraft.startHidden");
	private static boolean startedHidden;

	private static final SkyLink.SkyState sky = new SkyLink.SkyState();
	private static final SkyLink.McState mc = new SkyLink.McState();
	private static volatile boolean linked;
	private static boolean tookOver;
	private static boolean windowHidden;
	private static int appliedViewportW, appliedViewportH;

	// Teleport / hold state: SoH decides where the player is after loads, doors and respawns.
	private static int lastTeleportSeq = -1;
	private static int teleportAck;
	private static boolean teleportPending;
	private static LocalPlayer lastPlayer;
	private static Vec3 holdPos;
	private static Vec3 unlinkedHold;
	private static long holdSince;
	private static long qpcFreq;
	private static LocalPlayer eyePlayer;
	private static float eyeSmoothed;
	private static long frameCounter;
	private static int lastPacedSeq;
	private static boolean sohStalled;
	private static int exporterErrors;
	private static Vec3 nativeWalkPosition;
	private static long nextNativeServerPose;

	private SkyClient() {
	}

	public static boolean linked() {
		return linked;
	}

	/**
	 * True once SoH has connected in this session. From then on Minecraft never touches the
	 * real mouse or keyboard again (even if SoH closes), since its window is hidden.
	 */
	public static boolean tookOver() {
		return tookOver;
	}

	public static SkyLink.SkyState sky() {
		return sky;
	}

	/** Start of Minecraft.runTick: pull state and input from SoH before anything else runs. */
	public static void beginFrame() {
		SkyLink.poll();
		quitWithSoH(Minecraft.getInstance());
		if (START_HIDDEN && !startedHidden) {
			startedHidden = true;
			Minecraft minecraft = Minecraft.getInstance();
			hideWindowOnce(minecraft);
			minecraft.options.getSoundSourceOptionInstance(net.minecraft.sounds.SoundSource.MUSIC).set(0.0);
			minecraft.getMusicManager().stopPlaying();
		}
		boolean nowLinked = SkyLink.active();
		if (nowLinked) {
			SkyLink.readSkyState(sky); // on a torn read we simply keep last frame's state
			dev.sohcraft.world.SkyWater.refresh();
		} else {
			dev.sohcraft.world.SkyWater.clear();
		}
		if (nowLinked != linked) {
			linked = nowLinked;
			SoHCraft.LOG.info("SoHCraft: SoH link {}", linked ? "up" : "down");
			if (linked) {
				tookOver = true;
				unlinkedHold = null;
				SkyCollision.startConsumer();
				applyLinkedOptions();
			} else {
				InputBridge.releaseAll();
				LocalPlayer player = Minecraft.getInstance().player;
				unlinkedHold = player != null ? player.position() : null;
			}
		}
		if (!linked) {
			return;
		}

		Minecraft minecraft = Minecraft.getInstance();
		hideWindowOnce(minecraft);
		applyViewportSize(minecraft);
		MirrorWorld.openWhenReady(minecraft);

		if (sky.menuOpen() || sky.loading()) {
			InputBridge.releaseAll();
		}
		InputBridge.drain(minecraft);
		ProxySync.frame(minecraft);

		LocalPlayer player = minecraft.player;
        if (player == null) {
			lastPlayer = null;
            return;
        }

        dev.sohcraft.player.LinkPlayerScale.sync(player);

        // A new player object means we just joined or respawned: put it where SoH's player is.
		if (player != lastPlayer) {
			lastPlayer = player;
			teleportPending = true;
		}
		if (sky.teleportSeq != lastTeleportSeq) {
			lastTeleportSeq = sky.teleportSeq;
			teleportPending = true;
		}
		if (teleportPending && sky.inGame() && !sky.loading()) {
            if(!requestTeleport(minecraft, sky.x, sky.y, sky.z, sky.yaw, sky.pitch))return;
			teleportAck = sky.teleportSeq;
			teleportPending = false;
            holdPos = new Vec3(sky.x, sky.y, sky.z);
            holdSince = 0;
		}

		// Look direction is driven by SoH (zero-latency camera); MC uses it for everything else.
		if (minecraft.gui.screen() == null) {
			applyLook(player, sky.yaw, sky.pitch, false);
		}
		mirrorNativePlayer(minecraft, false);
	}

	// Minecraft is started with SoH (the SKSE plugin launches it), so it goes when that SoH has
	// closed for good: saved and shut down the normal way. -Dsohcraft.quitWithSoH=false keeps it
	// running instead (development: restarting SoH without restarting Minecraft).
	private static final boolean QUIT_WITH_SOH = Boolean.parseBoolean(System.getProperty("sohcraft.quitWithSoH", "true"));
	private static long sohGoneSince;
	private static long nextSoHCheck;
	// Started hidden by SoH but never connected: nobody can see or use this Minecraft, and it
	// would stop the next SoH from starting a fresh one ("already running"). It goes after this.
	private static final long NEVER_CONNECTED_QUIT_MS = 10 * 60 * 1000;
	private static final long STARTED_AT = System.currentTimeMillis();
	private static boolean gaveUpWaiting;

	private static void quitWithSoH(Minecraft minecraft) {
		int pid = SkyLink.sohPid();
		long now = System.currentTimeMillis();
		if (QUIT_WITH_SOH && START_HIDDEN && pid == 0 && !tookOver && !gaveUpWaiting && now - STARTED_AT > NEVER_CONNECTED_QUIT_MS) {
			gaveUpWaiting = true;
			SoHCraft.LOG.warn("SoHCraft: started hidden but SoH never connected in {} minutes; quitting", NEVER_CONNECTED_QUIT_MS / 60000);
			minecraft.stop();
			return;
		}
		if (!QUIT_WITH_SOH || pid == 0 || now < nextSoHCheck) {
			return;
		}
		nextSoHCheck = now + 1000;
		if (ProcessHandle.of(pid).map(ProcessHandle::isAlive).orElse(false)) {
			sohGoneSince = 0;
			return;
		}
		if (sohGoneSince == 0) {
			sohGoneSince = now;
		} else if (now - sohGoneSince > 5000) {
			SoHCraft.LOG.info("SoHCraft: SoH (pid {}) has closed; saving and quitting", pid);
			minecraft.stop();
		}
	}

	/** Called at the end of every client tick. */
	public static void clientTick(Minecraft minecraft) {
		MirrorWorld.tick(minecraft);
        GuestBridge.tick(minecraft);
        OnlineClient.tick(minecraft);
		DiscordPresence.tick(minecraft);
		SkyDigClient.tick(minecraft);
        SpinInput.tick(minecraft);
        SoHCraftKeys.tick(minecraft);
		freezeWhileUnlinked(minecraft);
		holdUntilReady(minecraft);
		SkyActorBodies.push(minecraft);
		publishTick(minecraft);
	}

	/**
	 * SoH went quiet (a long loading screen, a stall, or it closed). Its collision around the
	 * player may be about to change (interior doors), so keep the player exactly where they were
	 * instead of letting them fall; SoH puts them where they belong when it's back.
	 */
	private static void freezeWhileUnlinked(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (linked || !tookOver || player == null) {
			return;
		}
		if (unlinkedHold == null) {
			unlinkedHold = player.position();
		}
		player.setDeltaMovement(Vec3.ZERO);
		player.setPos(unlinkedHold.x, unlinkedHold.y, unlinkedHold.z);
		player.xo = unlinkedHold.x;
		player.yo = unlinkedHold.y;
		player.zo = unlinkedHold.z;
		player.resetFallDistance();
	}

	/**
	 * Hands SoH the raw physics tick (previous + latest feet, smoothed eye height, walk bob) with a
	 * QueryPerformanceCounter timestamp. SoH interpolates between them on its own frame clock,
	 * exactly like Minecraft's renderer does with partial ticks.
	 */
	private static void publishTick(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (!linked || player == null) {
			return;
		}
		if (qpcFreq == 0) {
			qpcFreq = SkyLink.qpcFrequency();
		}
		float tickMs = minecraft.level != null ? minecraft.level.tickRateManager().millisecondsPerTick() : 50.0F;
		// The tick really "happened" partial ticks ago (DeltaTracker keeps the remainder).
		float remainder = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
		mc.tickQpc = SkyLink.qpc() - (long) (remainder * tickMs * qpcFreq / 1000.0);
		mc.tickMs = tickMs;
		mc.prevX = player.xo;
		mc.prevY = player.yo;
		mc.prevZ = player.zo;
		mc.curX = player.getX();
		mc.curY = player.getY();
		mc.curZ = player.getZ();
		// Same smoothing as Camera.tick(): eye height eases halfway toward the target each tick.
		if (player != eyePlayer) {
			eyePlayer = player;
			eyeSmoothed = player.getEyeHeight();
		}
		mc.eyeHeightO = eyeSmoothed;
		eyeSmoothed += (player.getEyeHeight() - eyeSmoothed) * 0.5F;
		mc.eyeHeightT = eyeSmoothed;
		boolean bob = minecraft.options.bobView().get();
		var avatar = player.avatarState();
		mc.walkDistO = bob ? avatar.getInterpolatedWalkDistance(0.0F) : 0.0F;
		mc.walkDist = bob ? avatar.getInterpolatedWalkDistance(1.0F) : 0.0F;
		mc.bobO = bob ? avatar.getInterpolatedBob(0.0F) : 0.0F;
		mc.bob = bob ? avatar.getInterpolatedBob(1.0F) : 0.0F;
		SkyLink.writeMcState(mc);
	}

	/** Freeze the player until SoH's collision around them has arrived. */
	private static void holdUntilReady(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (!linked || player == null) {
			return;
		}
		if (sky.nativePlayer() && sky.inGame() && !sky.loading()) {
            // Native text/cinematics must remain visible and dismissible even
            // when a pickup began while Minecraft's inventory was open.
            if (sky.nativeCamera() && !sky.enemyMovement() && !sky.nativeVaulting() && minecraft.gui.screen() != null) {
                minecraft.gui.screen().onClose();
                InputBridge.releaseAll();
            }
			holdPos = null;
			holdSince = 0;
			mirrorNativePlayer(minecraft, true);
			return;
		}
		nativeWalkPosition = null;
		if (!sky.inGame() || sky.loading()) {
			// SoH is on its main menu or a loading screen: park the player where they are.
			if (holdPos == null) {
				holdPos = player.position();
			}
			teleportPending = true;
		}
		if (holdPos == null) {
			holdSince = 0;
			return;
		}
		if (holdSince == 0) {
			holdSince = System.currentTimeMillis();
		}
		int bx = (int) Math.floor(holdPos.x), by = (int) Math.floor(holdPos.y), bz = (int) Math.floor(holdPos.z);
		boolean known = SkyCollision.isKnown(bx, by - 1, bz) && SkyCollision.isKnown(bx, by, bz)
			&& SkyCollision.isKnown(bx, by - SkyCollision.REGION_SIZE, bz);
		// Release once there is actual ground below (or after a timeout, e.g. when mid-air on purpose).
        boolean ready = known && SkyCollision.itemTerrainReady(sky.collisionEpoch,bx,by,bz)
            && GuestBridge.teleportReady(minecraft,teleportAck) && player.connection.hasClientLoaded()
            && minecraft.level.getChunkSource().hasChunk(bx >> 4,bz >> 4)
            && (!Double.isNaN(SkyCollider.groundAt(holdPos.x, holdPos.y, holdPos.z, TriCollider.HANDOFF_FLOOR_TOLERANCE)) || System.currentTimeMillis() - holdSince > 6000);
		if (ready && sky.inGame() && !sky.loading()) {
			// SoH's feet can sit a fraction of a voxel inside our ground layer. Minecraft's
			// collision never pushes you out of a shape, so you'd drop through: lift out first.
            Vec3 safe = liftOutOfGeometry(holdPos);
            player.setPos(safe.x,safe.y,safe.z);
            player.xo=safe.x;player.yo=safe.y;player.zo=safe.z;
			if (safe.y != holdPos.y) {
				player.setPos(safe.x, safe.y, safe.z);
				player.yo = safe.y;
				SoHCraft.LOG.info("SoHCraft: lifted player {} blocks out of the ground", String.format("%.3f", safe.y - holdPos.y));
			}
			holdPos = null;
			return;
		}
		player.setDeltaMovement(Vec3.ZERO);
		player.setPos(holdPos.x, holdPos.y, holdPos.z);
		player.xo = holdPos.x;
		player.yo = holdPos.y;
		player.zo = holdPos.z;
		player.resetFallDistance();
	}

	private static Vec3 liftOutOfGeometry(Vec3 pos) {
		// A ceiling/upper floor must never replace the native entrance or Link's feet.
		double ground = SkyCollider.groundAt(pos.x, pos.y, pos.z, TriCollider.HANDOFF_FLOOR_TOLERANCE);
		return !Double.isNaN(ground) && ground > pos.y ? new Vec3(pos.x, ground, pos.z) : pos;
	}

	/** Cosmetic replacement under Zelda controls: never let Minecraft physics move Link. */
	private static void mirrorNativePlayer(Minecraft minecraft, boolean animateWalk) {
		LocalPlayer player = minecraft.player;
		if (!sky.nativePlayer() || !sky.inGame() || sky.loading() || player == null) {
			return;
		}
		Vec3 pose = new Vec3(sky.x, sky.y, sky.z);
        boolean crawling=sky.nativeCrawling(),vaulting=sky.nativeVaulting();
        Pose nativePose=crawling ? Pose.SWIMMING : vaulting ? Pose.CROUCHING : Pose.STANDING;
        player.setPose(nativePose);
		if (animateWalk) {
			float speed = sky.riding() || nativeWalkPosition == null ? 0.0F : (float) Math.min(1.0,
				pose.subtract(nativeWalkPosition).horizontalDistance() * 4.0);
			player.walkAnimation.update(speed, 0.4F, 1.0F);
			nativeWalkPosition = pose;
		}
		player.setPos(sky.x, sky.y, sky.z);
		player.xo = sky.x;
		player.yo = sky.y;
		player.zo = sky.z;
		player.setDeltaMovement(Vec3.ZERO);
		player.resetFallDistance();
		applyLook(player, sky.yaw, sky.pitch, false);
		player.yRotO = player.yHeadRot = player.yHeadRotO = sky.yaw;
        player.yBodyRot = player.yBodyRotO = sky.riding() ? sky.riderYaw : sky.yaw;
		long now = System.currentTimeMillis();
		var server = minecraft.getSingleplayerServer();
		if (server != null && now >= nextNativeServerPose) {
			nextNativeServerPose = now + 50;
			var uuid = player.getUUID();
			float nativeYaw = sky.yaw;
            boolean riding = sky.nativeMotion();
			server.execute(() -> {
				ServerPlayer sp = server.getPlayerList().getPlayer(uuid);
				if (sp != null) {
					sp.setPose(nativePose);
                    sp.setPos(pose.x, pose.y, pose.z);
                    // Moving the host's native rider also advances the packet
                    // baseline; otherwise the next packet applies that delta twice.
                    if(riding)sp.connection.resetPosition();
					sp.setDeltaMovement(Vec3.ZERO);
					sp.setYRot(nativeYaw);
					sp.setXRot(0.0F);
					sp.resetFallDistance();
				}
			});
		}
	}

	private static void applyLook(LocalPlayer player, float yaw, float pitch, boolean resetSway) {
		// SoH wraps yaw at +/-180. Vanilla hand sway uses ordinary subtraction/lerp,
		// so both history samples must share the same turn as the new look direction.
		if (resetSway) {
			player.yBob = player.yBobO = yaw;
			player.xBob = player.xBobO = pitch;
		} else {
			player.yBob = ViewModelAngles.nearest(player.yBob, yaw);
			player.yBobO = ViewModelAngles.nearest(player.yBobO, player.yBob);
		}
		player.setYRot(yaw);
		player.setXRot(pitch);
		player.yRotO = yaw;
		player.xRotO = pitch;
	}

    private static boolean requestTeleport(Minecraft minecraft, double x, double y, double z, float yaw, float pitch) {
        if(!minecraft.isLocalServer()&&!GuestBridge.requestTeleport(sky.teleportSeq,x,y,z,yaw,pitch))return false;
		LocalPlayer player = minecraft.player;
		applyLook(player, yaw, pitch, true);
		player.setPos(x, y, z);
		player.setDeltaMovement(Vec3.ZERO);
		player.resetFallDistance();
		var server = minecraft.getSingleplayerServer();
		if (server != null) {
			var uuid = player.getUUID();
			server.execute(() -> {
				ServerPlayer sp = server.getPlayerList().getPlayer(uuid);
				if (sp != null) {
					sp.teleportTo(x, y, z);
					sp.setYRot(yaw);
					sp.setXRot(pitch);
					sp.resetFallDistance();
				}
			});
		}
        SoHCraft.LOG.info("SoHCraft: teleported to {} {} {}", x, y, z);
        return true;
	}

	/** After GameRenderer.render(): report the player to SoH and ship the overlay frame. */
	public static void afterRender() {
		if (!linked) {
			return;
		}
		Minecraft minecraft = Minecraft.getInstance();
		LocalPlayer player = minecraft.player;
		int flags = 0;
		if (player != null && minecraft.level != null) {
			float partial = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
			Vec3 feet = player.getPosition(partial);
			Camera camera = minecraft.gameRenderer.mainCamera();
			flags |= Proto.MC_IN_WORLD;
            if (((dev.sohcraft.player.BootsAccess)player).sohcraft$hovering()) flags |= Proto.MC_HOVERING;
            if (GameplayConfig.marketReDeadFreeze()) flags |= Proto.MC_MARKET_REDEAD_FREEZE;
			if (player.onGround()) {
				flags |= Proto.MC_ON_GROUND;
			}
			if (player.isShiftKeyDown()) {
				flags |= Proto.MC_SNEAKING;
			}
			if (player.isSprinting()) {
				flags |= Proto.MC_SPRINTING;
			}
			if (player.isDeadOrDying()) {
				flags |= Proto.MC_DEAD;
			}
			if (player.isSwimming() || dev.sohcraft.player.ZeldaBoots.ironWater(player)) {
				flags |= Proto.MC_SWIMMING;
			}
            if(player.isInWater())flags |= Proto.MC_IN_WATER;
			if (player.getAbilities().flying) {
				flags |= Proto.MC_FLYING;
			}
            if (dev.sohcraft.item.ZeldaItems.isShield(player.getMainHandItem())
                || dev.sohcraft.item.ZeldaItems.isShield(player.getOffhandItem())) flags |= Proto.MC_SHIELD;
            if(player.getMainHandItem().getItem() instanceof dev.sohcraft.item.ZeldaItem && player.isUsingItem()) flags|=Proto.MC_ZELDA_USE;
            if (player.isBlocking()) flags |= Proto.MC_BLOCKING;
            if (player.onClimbable()) flags |= Proto.MC_CLIMBING;
            if(sky.riding() && minecraft.gui.screen()==null) {
                if(minecraft.options.keyUp.isDown())flags|=Proto.MC_RIDE_FORWARD;
                if(minecraft.options.keyDown.isDown())flags|=Proto.MC_RIDE_BACK;
                if(minecraft.options.keyLeft.isDown())flags|=Proto.MC_RIDE_LEFT;
                if(minecraft.options.keyRight.isDown())flags|=Proto.MC_RIDE_RIGHT;
                if(minecraft.options.keyJump.isDown())flags|=Proto.MC_RIDE_ACTION;
            }
            if (minecraft.getDebugOverlay().showDebugScreen() || minecraft.getDebugOverlay().showProfilerChart()
                || minecraft.getDebugOverlay().showFpsCharts() || minecraft.getDebugOverlay().showNetworkCharts()) flags |= Proto.MC_DEBUG_OVERLAY;
            var health = GuestBridge.health(minecraft);
            mc.healthSession = health.session();
            mc.healthRevision = health.revision();
            mc.healthDelta = health.delta();
            mc.health = player.getHealth();
			mc.maxHealth = player.getMaxHealth();
			mc.x = feet.x;
			mc.y = feet.y;
			mc.z = feet.z;
			mc.yaw = player.getYRot();
			mc.pitch = player.getXRot();
			// The eye, not the camera: in third person Minecraft's camera sits behind or in front.
			Vec3 eye = camera.isDetached() ? player.getEyePosition(partial) : camera.position();
			mc.eyeHeight = (float) (eye.y - feet.y);
			mc.eyeX = eye.x;
			mc.eyeY = eye.y;
			mc.eyeZ = eye.z;
			mc.fov = camera.getFov();
			// Minecraft's F5 camera: SoH puts its camera where Minecraft's would be.
			mc.cameraMode = minecraft.options.getCameraType().ordinal();
			mc.cameraDistance = camera.isDetached() ? (float) camera.position().distanceTo(player.getEyePosition(partial)) : 0.0F;
			// Walk bob, exactly what GameRenderer.bobView() uses this frame.
			var entityState = minecraft.gameRenderer.gameRenderState().levelRenderState.cameraRenderState.entityRenderState;
			boolean bob = minecraft.options.bobView().get() && entityState.isPlayer;
			mc.bobPhase = bob ? entityState.backwardsInterpolatedWalkDistance : 0.0F;
			mc.bobAmount = bob ? entityState.bob : 0.0F;
		}
		if (minecraft.gui.screen() != null) {
			flags |= Proto.MC_SCREEN_OPEN;
		}
		mc.platformId=sky.nativePlayer()?0:MovingPlatformRider.platformId();
        mc.flags = flags;
		mc.sensitivity = minecraft.options.sensitivity().get().floatValue();
        mc.teleportAck = holdPos == null && GuestBridge.teleportReady(minecraft,teleportAck) ? teleportAck : teleportAck - 1;
		mc.guiScale = minecraft.getWindow().getGuiScale();
		mc.frameCounter = ++frameCounter;
		SkyLink.writeMcState(mc);

		if ((flags & Proto.MC_IN_WORLD) != 0) {
			try {
				WorldExporter.frame(minecraft, minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false));
			} catch (RuntimeException e) {
				if (exporterErrors++ < 5) {
					SoHCraft.LOG.error("SoHCraft: world export failed", e);
				}
			}
			// Fixed Zelda views use Zelda's HUD. Avoid a full-resolution GPU readback
			// and shared-memory copy of an overlay the native game will not display.
			if (!sky.nativeCamera() || minecraft.gui.screen() != null || (flags & Proto.MC_DEBUG_OVERLAY) != 0) FrameExporter.capture(minecraft);
		}
	}

	/** End of the frame: render at most once per SoH frame instead of spinning freely. */
	public static void paceFrame() {
		if (!linked) {
			return;
		}
		if (sohStalled && (SkyLink.skyStateSeq() >>> 1) == lastPacedSeq) {
			return; // SoH is paused (menu / alt-tab): don't block every frame waiting for it
		}
		sohStalled = false;
		long deadline = System.nanoTime() + 25_000_000L;
		// SkyState.seq advances by 2 per SoH frame (odd while writing).
		while ((SkyLink.skyStateSeq() >>> 1) == lastPacedSeq && System.nanoTime() < deadline) {
			Thread.onSpinWait();
			if (deadline - System.nanoTime() > 2_000_000L) {
				Thread.yield();
			}
		}
		int seqNow = SkyLink.skyStateSeq() >>> 1;
		sohStalled = seqNow == lastPacedSeq;
		lastPacedSeq = seqNow;
	}

	private static void applyLinkedOptions() {
		Minecraft minecraft = Minecraft.getInstance();
		var options = minecraft.options;
		options.pauseOnLostFocus = false;
		options.vignette().set(false);
		options.enableVsync().set(false);
		options.framerateLimit().set(260);
		// Minecraft doesn't draw the world itself; these only decide how far out placed blocks,
		// arrows and SoH NPC stand-ins stay loaded and simulated.
		options.renderDistance().set(8);
		options.simulationDistance().set(8);
		options.autoJump().set(false);
		options.onboardAccessibility = false;
		if (options.tutorialStep != net.minecraft.client.tutorial.TutorialSteps.NONE) {
			minecraft.getTutorial().setStep(net.minecraft.client.tutorial.TutorialSteps.NONE);
		}
		options.getSoundSourceOptionInstance(net.minecraft.sounds.SoundSource.MUSIC).set(0.0);
		options.save();
	}

	private static void hideWindowOnce(Minecraft minecraft) {
		if (windowHidden || SHOW_WINDOW) {
			return;
		}
		windowHidden = true;
		SDLVideo.SDL_HideWindow(minecraft.getWindow().handle());
		SoHCraft.LOG.info("SoHCraft: game window hidden (run with -Dsohcraft.showWindow=true to keep it)");
	}

	private static void applyViewportSize(Minecraft minecraft) {
		int w = Math.min(sky.viewportW, Proto.MAX_OVERLAY_W);
		int h = Math.min(sky.viewportH, Proto.MAX_OVERLAY_H);
		if (w <= 0 || h <= 0 || (w == appliedViewportW && h == appliedViewportH)) {
			return;
		}
		appliedViewportW = w;
		appliedViewportH = h;
		minecraft.getWindow().setWindowed(w, h);
		SoHCraft.LOG.info("SoHCraft: sizing overlay to SoH viewport {}x{}", w, h);
	}
}
