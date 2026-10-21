package dev.sohcraft.combat;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.object.builder.v1.entity.FabricDefaultAttributeRegistry;
import net.minecraft.core.Registry;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.damagesource.DamageSources;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.MobCategory;
import org.jspecify.annotations.Nullable;

/**
 * Combat between the Minecraft player and SoH actors, server side.
 *
 * <p>Every SoH actor near the player gets an invisible {@link SoHActorEntity} at its exact
 * position. Minecraft weapons hit those like any mob; accepted hits and critical/weapon flags
 * are sent to SoH, whose native enemy damage tables decide the damage and effects.
 */
public final class SkyCombat {
	public static final ResourceKey<EntityType<?>> SOH_ACTOR_KEY =
		ResourceKey.create(Registries.ENTITY_TYPE, Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID, "soh_actor"));
	public static final EntityType<SoHActorEntity> SOH_ACTOR = Registry.register(
		BuiltInRegistries.ENTITY_TYPE,
		SOH_ACTOR_KEY,
		EntityType.Builder.<SoHActorEntity>of(SoHActorEntity::new, MobCategory.MISC)
			.sized(0.6F, 1.8F)
			.noSave()
			.noSummon()
			.noLootTable()
			.clientTrackingRange(10)
			.updateInterval(1)
			.build(SOH_ACTOR_KEY)
	);

	/** SoH damage is divided by this for Minecraft (a 15-damage bandit swing = 3 = 1.5 hearts). */
	public static final float SOH_TO_MC_DAMAGE = 1.0F;

	private static final Map<Integer, SoHActorEntity> PROXIES = new HashMap<>();
	public static volatile java.util.UUID localPlayerId;
    public static volatile boolean localGuest;
    private static final Map<java.util.UUID,Map<Integer,SoHActorEntity>> GUEST_PROXIES=new HashMap<>();
    private static final Map<java.util.UUID,Integer> EPOCHS=new HashMap<>();
    public static SoHActorEntity proxy(ServerPlayer player,int formId){
        var map=dev.sohcraft.net.SkyNet.isHost(player)?PROXIES:GUEST_PROXIES.get(player.getUUID());
        return map==null?null:map.get(formId);
    }
    public static void removePlayer(java.util.UUID id){var map=GUEST_PROXIES.remove(id);if(map!=null)map.values().forEach(Entity::discard);EPOCHS.remove(id);}
    public static void clear(){removeAll();GUEST_PROXIES.values().forEach(m->m.values().forEach(Entity::discard));GUEST_PROXIES.clear();EPOCHS.clear();}
    private static final List<SkyLink.Actor> ACTORS = new ArrayList<>();

	private SkyCombat() {
	}

	public static void init() {
		FabricDefaultAttributeRegistry.register(SOH_ACTOR, LivingEntity.createLivingAttributes());
		ServerTickEvents.END_SERVER_TICK.register(SkyCombat::serverTick);
	}

	public static @Nullable SoHActorEntity proxy(int formId) {
		return PROXIES.get(formId);
	}

	private static void serverTick(MinecraftServer server) {
        if(!server.getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME))return;
        SharedHealth.tick(server);
        SpinAttack.tick(server);
		List<ServerPlayer> players = server.getPlayerList().getPlayers();
		if (!SkyLink.active() || players.isEmpty()) {
			clear();
			return;
		}
		for (ServerPlayer player : players) {
            pickUpNearby(player);
            Map<Integer,SoHActorEntity> proxies;
            List<SkyLink.Actor> actors;
            if(dev.sohcraft.net.SkyNet.isHost(player)) {
                proxies=PROXIES;
                if(!SkyLink.readActors(ACTORS))continue;
                actors=ACTORS;
            }else{
                var guest=dev.sohcraft.net.PlayerBridge.guest(player);
                if(guest==null){removePlayer(player.getUUID());continue;}
                proxies=GUEST_PROXIES.computeIfAbsent(player.getUUID(),id->new HashMap<>());
                int epoch=guest.state.sky().collisionEpoch;
                var old=EPOCHS.put(player.getUUID(),epoch);
                if(old!=null&&old!=epoch){proxies.values().forEach(Entity::discard);proxies.clear();}
                actors=guest.state.actors();
            }
            sync(player.level(),actors,proxies,player.getUUID());
            for (SoHActorEntity proxy : proxies.values()) {
                float[] hit=proxy.takeHit();
                if(hit!=null&&(hit[0]>0||hit[3]>0))dev.sohcraft.net.PlayerBridge.event(player,
                    Proto.EV_HIT_ACTOR,proxy.formId(),hit[0],hit[1],hit[2],hit[3],Float.floatToRawIntBits(hit[4]),Float.floatToRawIntBits(hit[5]));
            }
        }
    }

	private static void sync(ServerLevel level,List<SkyLink.Actor> ACTORS,Map<Integer,SoHActorEntity> PROXIES,java.util.UUID owner) {
		Map<Integer, SkyLink.Actor> live = new HashMap<>();
		for (SkyLink.Actor a : ACTORS) {
			if (!a.dead()) {
				live.put(a.formId(), a);
			}
		}
		for (Iterator<Map.Entry<Integer, SoHActorEntity>> it = PROXIES.entrySet().iterator(); it.hasNext(); ) {
			Map.Entry<Integer, SoHActorEntity> e = it.next();
			SoHActorEntity proxy = e.getValue();
			if (!live.containsKey(e.getKey()) || proxy.isRemoved() || proxy.level() != level) {
				proxy.discard();
				it.remove();
			}
		}
		int before = PROXIES.size();
		for (SkyLink.Actor a : live.values()) {
			SoHActorEntity proxy = PROXIES.get(a.formId());
			if (proxy == null) {
				proxy = new SoHActorEntity(SOH_ACTOR, level);
				proxy.setFormId(a.formId());
                proxy.setOwner(owner);
				proxy.setActorFlags(a.flags());
				proxy.setSize(a.width(), a.height());
				proxy.snapTo(a.x(), a.y(), a.z(), a.yaw(), 0.0F);
				if (!a.name().isEmpty()) {
					proxy.setCustomName(Component.literal(a.name()));
				}
				if (!level.addFreshEntity(proxy)) {
					continue;
				}
				PROXIES.put(a.formId(), proxy);
				continue;
			}
			proxy.setActorFlags(a.flags());
			proxy.setSize(a.width(), a.height());
			proxy.setPos(a.x(), a.y(), a.z());
			proxy.setYRot(a.yaw());
			proxy.setYHeadRot(a.yaw());
			stepOnTriggers(level, proxy);
		}
		if (PROXIES.size() != before && (PROXIES.size() % 5 == 0 || PROXIES.size() < 5)) {
			SoHCraft.LOG.info("SoHCraft: {} SoH actors mirrored as hittable stand-ins", PROXIES.size());
		}
	}

	/**
	 * SoH's NPCs press pressure plates and trip tripwires. Their stand-ins are placed, not moved
	 * (no physics), so Minecraft never checks what they step into; do it for those blocks here.
	 */
	private static void stepOnTriggers(ServerLevel level, SoHActorEntity proxy) {
		var box = proxy.getBoundingBox().deflate(1.0E-5);
		var from = net.minecraft.core.BlockPos.containing(box.minX, box.minY, box.minZ);
		var to = net.minecraft.core.BlockPos.containing(box.maxX, box.maxY, box.maxZ);
		for (var pos : net.minecraft.core.BlockPos.betweenClosed(from, to)) {
			var state = level.getBlockState(pos);
			if (state.getBlock() instanceof net.minecraft.world.level.block.BasePressurePlateBlock
				|| state.getBlock() instanceof net.minecraft.world.level.block.TripWireBlock) {
				state.entityInside(level, pos, proxy, net.minecraft.world.entity.InsideBlockEffectApplier.NOOP, true);
			}
		}
	}

	/**
	 * Items and stuck arrows on SoH ground rest on its collision voxels, which on steep or rough
	 * terrain can sit a little off from where the player (on SoH's exact triangles) stands.
	 * Touch them over a slightly bigger area than vanilla's so walking over them picks them up.
	 * playerTouch applies all of Minecraft's own rules (pickup delay, owner, inventory space).
	 */
	private static void pickUpNearby(ServerPlayer player) {
		if (!player.isAlive() || player.isSpectator()) {
			return;
		}
		for (Entity entity : player.level().getEntities(player, player.getBoundingBox().inflate(1.25, 1.0, 1.25))) {
			if (!entity.isRemoved() && (entity instanceof net.minecraft.world.entity.item.ItemEntity
				|| entity instanceof net.minecraft.world.entity.projectile.arrow.AbstractArrow)) {
				entity.playerTouch(player);
			}
		}
	}

	private static void removeAll() {
		if (PROXIES.isEmpty()) {
			return;
		}
		PROXIES.values().forEach(Entity::discard);
		PROXIES.clear();
	}

	/**
	 * SoH hit the player. Runs on the server thread. {@code kind} is a Proto.HURT_* value and
	 * {@code sohDamage} is what SoH would have taken off the player's health.
	 */
	public static void hurtPlayer(ServerPlayer player, int kind, float sohDamage, int attackerFormId, int flags) {
		if (!player.isAlive() || sohDamage <= 0.0F) {
			return;
		}
		ServerLevel level = player.level();
		SoHActorEntity attacker = proxy(player,attackerFormId);
		if (attacker != null && attacker.distanceToSqr(player) > 24.0 * 24.0) {
			attacker = null; // a guest's own NPC with the same form id as one of the host's
		}
		DamageSources sources = level.damageSources();
		DamageSource source = switch (kind) {
			case Proto.HURT_MELEE -> attacker != null ? sources.mobAttack(attacker) : sources.generic();
			case Proto.HURT_PROJECTILE -> attacker != null ? sources.mobProjectile(attacker, attacker) : sources.generic();
			case Proto.HURT_MAGIC -> attacker != null ? sources.indirectMagic(attacker, attacker) : sources.magic();
			default -> sources.generic();
		};
		float damage = sohDamage / SOH_TO_MC_DAMAGE;
		float healthBefore = player.getHealth();
		boolean blocking = player.isBlocking();
		boolean hurt = player.hurtServer(level, source, damage);
		trainDefence(player, damage, blocking && player.getHealth() >= healthBefore - 1.0E-3F);
		SoHCraft.LOG.info("SoHCraft: SoH hit the player for {} ({} Minecraft): health {} -> {}{}", sohDamage, damage, healthBefore, player.getHealth(),
			hurt ? "" : " (blocked/immune)");
		if (hurt && attacker != null && (flags & Proto.HURT_POWER_ATTACK) != 0 && !player.isBlocking()) {
			// Power attacks shove harder, like a sprint hit does in Minecraft.
			player.knockback(0.5, attacker.getX() - player.getX(), attacker.getZ() - player.getZ(), source, damage);
		}
	}

	/**
	 * SoH skills for taking a hit: Block when the shield caught it, otherwise Light or Heavy
	 * Armor by what the player mostly wears (leather, chainmail, gold, copper and turtle count as
	 * light; iron, diamond and netherite as heavy). Only the host's own SoH is told.
	 */
	private static void trainDefence(ServerPlayer player, float damage, boolean blocked) {
		if (!dev.sohcraft.net.SkyNet.isHost(player) || damage <= 0.0F) {
			return;
		}
		if (blocked) {
			SkyLink.pushEvent(Proto.EV_SKILL_USE, Proto.SKILL_BLOCK, damage, 0.0F, 0.0F, 0.0F, 0);
			return;
		}
		int light = 0, heavy = 0;
		for (var slot : new net.minecraft.world.entity.EquipmentSlot[] { net.minecraft.world.entity.EquipmentSlot.HEAD, net.minecraft.world.entity.EquipmentSlot.CHEST,
			net.minecraft.world.entity.EquipmentSlot.LEGS, net.minecraft.world.entity.EquipmentSlot.FEET }) {
			var stack = player.getItemBySlot(slot);
			if (stack.isEmpty()) {
				continue;
			}
			String path = net.minecraft.core.registries.BuiltInRegistries.ITEM.getKey(stack.getItem()).getPath();
			if (path.startsWith("iron_") || path.startsWith("diamond_") || path.startsWith("netherite_")) {
				heavy++;
			} else {
				light++;
			}
		}
		if (light + heavy > 0) {
			SkyLink.pushEvent(Proto.EV_SKILL_USE, heavy > light ? Proto.SKILL_HEAVY_ARMOR : Proto.SKILL_LIGHT_ARMOR, damage * (light + heavy) / 4.0F, 0.0F, 0.0F,
				0.0F, 0);
		}
	}

	/** Form id of the SoH actor behind a damage source, or 0. */
	public static int attackerFormId(DamageSource source) {
		return source.getEntity() instanceof SoHActorEntity proxy ? proxy.formId() : 0;
	}
}
