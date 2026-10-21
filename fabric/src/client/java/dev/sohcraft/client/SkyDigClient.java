package dev.sohcraft.client;

import static dev.sohcraft.link.Proto.DIG_STONE;

import dev.sohcraft.client.render.WorldExporter;
import dev.sohcraft.net.SkyNet;
import dev.sohcraft.world.SkyClip;
import dev.sohcraft.world.SkyCollision;
import dev.sohcraft.world.SkyDig;
import dev.sohcraft.world.SkyRay;
import it.unimi.dsi.fastutil.longs.Long2ObjectOpenHashMap;
import java.util.List;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.particle.TerrainParticle;
import net.minecraft.client.resources.sounds.SimpleSoundInstance;
import net.minecraft.client.resources.sounds.SoundInstance;
import net.minecraft.sounds.SoundSource;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.ChunkPos;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.LevelChunk;
import net.minecraft.world.level.chunk.status.ChunkStatus;
import org.jspecify.annotations.Nullable;

/**
 * The digging player's side of {@link SkyDig}: mining SoH geometry asks the server to open one cell. Saved masks, virtual boundaries
 * and progress decals are sent independently of real Minecraft blocks.
 */
public final class SkyDigClient {
	private SkyDigClient() {
	}


	// Mining a SoH surface: which cell, how far along (0..1), on which tick last.
	private static @Nullable BlockPos mining;
	private static float progress;
    private static SkyRay.Hit miningHit;
    public record MiningPreview(BlockPos cell,SkyRay.Hit hit,int stage) {}
    public static MiningPreview preview() {
        return mining!=null && miningHit!=null && ticks-miningTick<=2 && progress>0 ?
            new MiningPreview(mining,miningHit,Math.min(9,(int)(progress*10))):null;
    }
	private static int miningTick;
	private static int hits;
	private static int ticks;
	private static final Long2ObjectOpenHashMap<SkyDig.DugColumn> SEEN = new Long2ObjectOpenHashMap<>();
	private static final SkyDig.DugColumn NONE = new SkyDig.DugColumn(List.of());
	private static int seenWorld = Integer.MIN_VALUE;
	private static int pollTicks;
    private static int seenGeneration=-1;
    private static ClientLevel revisionLevel;
    private static int revisionGeneration=-1, revisionToken=java.util.concurrent.ThreadLocalRandom.current().nextInt();
    /** An opaque render-mask revision also distinguishes Minecraft worlds in one process. */
    public static int transportRevision() {
        var level=Minecraft.getInstance().level;
        if(level==null)return revisionToken;
        int generation=SkyDig.policy(level).generation();
        if(level!=revisionLevel || generation!=revisionGeneration) {
            revisionLevel=level;revisionGeneration=generation;revisionToken++;
        }
        return revisionToken;
    }

	/** The SoH world the player is in (worldspace or interior cell). */
	public static int world() {
		return SkyClient.sky().worldId;
	}

	/**
	 * The player attacked (clicked or held) SoH geometry under the crosshair: mining it, as long
	 * as mining the block it's made of would take. Returns true if it's being mined.
	 */
	public static boolean attack(Minecraft minecraft) {
		if (!(minecraft.hitResult instanceof SkyClip.SoHHitResult result) || minecraft.level == null || minecraft.player == null || minecraft.gameMode == null) {
			return false;
		}
		GameType mode = minecraft.gameMode.getPlayerMode();
		if (mode == GameType.ADVENTURE || mode == GameType.SPECTATOR || !SkyDig.policy(minecraft.level).enabled()) {
			return false; // (a guest asks anyway: the host's setting decides)
		}
		SkyRay.Hit hit = result.hit;
		if (hit.tri() == null || !hit.tri().diggable) {
			return false; // a building, or something else that stays
		}
		int[] cell = SkyRay.surfaceCell(hit);
		BlockPos pos = new BlockPos(cell[0], cell[1], cell[2]);
		BlockState here = minecraft.level.getBlockState(pos);
		if (!here.isAir() && !here.canBeReplaced()) {
			return false;
		}
		if (SkyDig.isDug(minecraft.level, world(), pos)) {
			return false;
		}
		// Once a tick (a click and a held button can both land in the same one).
		if (pos.equals(mining) && miningTick == ticks) {
			return true;
		}
		if (!pos.equals(mining) || ticks - miningTick > 2) {
			mining = pos;
			progress = 0.0F;
			hits = 0;
		}
		miningTick = ticks;miningHit=hit;
		int material = hit.tri().material == 0 ? DIG_STONE : hit.tri().material;
		BlockState state = SkyDig.materialState(material);
		progress += minecraft.player.getAbilities().instabuild ? 1.0F : state.getDestroyProgress(minecraft.player, minecraft.level, pos);
		if (hits++ % 4 == 0) {
			var sound = state.getSoundType();
			minecraft.getSoundManager().play(new SimpleSoundInstance(
				sound.getHitSound(), SoundSource.BLOCKS, (sound.getVolume() + 1.0F) / 8.0F, sound.getPitch() * 0.5F, SoundInstance.createUnseededRandom(), pos
			));
			minecraft.particleEngine.add(new TerrainParticle(minecraft.level, hit.x() + hit.nx() * 0.05, hit.y() + hit.ny() * 0.05, hit.z() + hit.nz() * 0.05, 0.0, 0.0, 0.0, state, pos)
				.setPower(0.2F).scale(0.6F));
		}
		if (progress >= 1.0F) {
			ClientPlayNetworking.send(new SkyNet.DigOpen(world(), pos, material));
            // Virtual hole walls are classified from unchanged original surfaces.
			mining = null;
			progress = 0.0F;
		}
		return true;
	}

    /** Placed blocks stay independent of the native terrain mask. */
    public static void blockChanged(ClientLevel level, BlockPos pos, BlockState before, BlockState after) {}

	public static void tick(Minecraft minecraft) {
		ticks++;
        if(!minecraft.options.keyAttack.isDown() || minecraft.level==null || !SkyDig.policy(minecraft.level).enabled()) {
            mining=null;miningHit=null;progress=0;
        }
		ClientLevel level = minecraft.level;
		if (level == null || minecraft.player == null) {
			SEEN.clear();
			SkyDig.clientDug = null;
			return;
		}
		int world = world();
		SkyDig.clientWorld = world;
		SkyDig.clientDug = (x, y, z) -> SkyDig.isDug(level, world, new BlockPos(x, y, z));
        int generation=transportRevision();
        if(generation!=seenGeneration || world!=seenWorld) {
            var header=java.nio.ByteBuffer.allocate(8).order(java.nio.ByteOrder.LITTLE_ENDIAN).putInt(world).putInt(generation).flip();
            if(dev.sohcraft.link.SkyLink.writeRender(dev.sohcraft.link.Proto.REN_TERRAIN_RESET,header,java.nio.ByteBuffer.allocate(0))) {
                seenGeneration=generation;SEEN.clear();SkyDig.wallsChanged();
                // Resend every exported section to remove walls too, without changing real blocks.
                WorldExporter.terrainReset();
            }
        }
		if (++pollTicks % 5 == 0) {
			pollDug(minecraft, level);
		}
		// SoH's geometry around dug cells arrived or changed: their walls are drawn again.
		SkyCollision.takeChangedRegions(key -> {
			int rx = BlockPos.getX(key), ry = BlockPos.getY(key), rz = BlockPos.getZ(key);
			SkyDig.wallsChanged(rx, ry, rz, rx + 7, ry + 7, rz + 7);
			for (int sx = (rx - 1) >> 4; sx <= (rx + 8) >> 4; sx++) {
				for (int sz = (rz - 1) >> 4; sz <= (rz + 8) >> 4; sz++) {
					LevelChunk chunk = level.getChunkSource().getChunk(sx, sz, ChunkStatus.FULL, false);
					if (chunk == null) {
						continue;
					}
					for (int sy = (ry - 1) >> 4; sy <= (ry + 8) >> 4; sy++) {
						if (dugBits(chunk, sy) != null) {
							WorldExporter.markDirty(sx, sy, sz);
						}
					}
				}
			}
		});
	}

    public static boolean hasNearbyDug(ClientLevel level,int sx,int sy,int sz) {
        for(int x=sx-1;x<=sx+1;x++)for(int z=sz-1;z<=sz+1;z++) {
            var chunk=level.getChunkSource().getChunk(x,z,ChunkStatus.FULL,false);
            if(chunk==null)continue;
            var column=SkyDig.column(chunk);
            for(int y=sy-1;y<=sy+1;y++)if(column.bits(world(),y)!=null)return true;
        }
        return false;
    }

	/** Dug cells of this section in the current SoH world, or null. */
	public static long @Nullable [] dugBits(LevelChunk chunk, int sectionY) {
		SkyDig.DugColumn column = SkyDig.column(chunk);
		return column.bits(world(), sectionY);
	}

	/** SoH needs every dug cell again (it cleared them). */
	public static void resendAll() {
		SEEN.clear();seenGeneration=-1;
	}

	// Chunks whose dug cells changed (or the player changed SoH world): their sections go to SoH.
	private static void pollDug(Minecraft minecraft, ClientLevel level) {
		int world = world();
		boolean worldChanged = world != seenWorld;
		seenWorld = world;
		if (worldChanged) {
			SkyDig.wallsChanged();
		}
		int radius = minecraft.options.getEffectiveRenderDistance() + 1;
		int pcx = minecraft.player.getBlockX() >> 4, pcz = minecraft.player.getBlockZ() >> 4;
		for (int cx = pcx - radius; cx <= pcx + radius; cx++) {
			for (int cz = pcz - radius; cz <= pcz + radius; cz++) {
				long key = ChunkPos.pack(cx, cz);
				LevelChunk chunk = level.getChunkSource().getChunk(cx, cz, ChunkStatus.FULL, false);
				if (chunk == null) {
					SEEN.remove(key);
					continue;
				}
				SkyDig.DugColumn column = SkyDig.column(chunk);
				if (column == null) {
					column = NONE;
				}
				SkyDig.DugColumn previous = SEEN.get(key);
				if (previous == column && !worldChanged) {
					continue;
				}
				SEEN.put(key, column);
				for (SkyDig.DugColumn c : new SkyDig.DugColumn[] { column, previous == null ? NONE : previous }) {
					for (SkyDig.DugSection s : c.sections()) {
						if (worldChanged || s.world() == world) {
							// Its walls, and the walls next door (a dug cell can open one up).
							WorldExporter.markDirtyNow(cx, s.sectionY(), cz);
							WorldExporter.markDirty(cx - 1, s.sectionY(), cz);
							WorldExporter.markDirty(cx + 1, s.sectionY(), cz);
							WorldExporter.markDirty(cx, s.sectionY() - 1, cz);
							WorldExporter.markDirty(cx, s.sectionY() + 1, cz);
							WorldExporter.markDirty(cx, s.sectionY(), cz - 1);
							WorldExporter.markDirty(cx, s.sectionY(), cz + 1);
						}
					}
				}
			}
		}
		if (SEEN.size() > 8192) {
			SEEN.clear();
		}
	}
}
