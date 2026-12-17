// SkyCraft shared-memory protocol (Skyrim SKSE plugin <-> Minecraft Fabric mod).
//
// This header is the single source of truth for the byte layout. The Java side mirrors it in
// fabric/src/main/java/dev/skycraft/link/Proto.java; if you change anything here, change it
// there too and bump kVersion.
//
// All multi-byte values are little-endian. Skyrim creates the mapping; Minecraft opens it.
// Coordinates in this protocol are always Minecraft space (blocks, Y up, Z south) unless noted.
#pragma once

#include <cstdint>

namespace sohcraft::proto
{
	inline constexpr std::uint32_t kMagic = 0x43484F53;  // "SKYC"
	inline constexpr std::uint32_t kVersion = 38;
	inline constexpr wchar_t       kMappingName[] = L"Local\\SoHCraft_v1";

	// 1 Minecraft block == 70 Skyrim units (Skyrim player ~128 units tall, MC player 1.8 blocks).
	inline constexpr double kUnitsPerBlock = 40.0;

	// ---- region offsets ---------------------------------------------------------------------
	inline constexpr std::uint64_t kOffHeader = 0x0;
	inline constexpr std::uint64_t kOffSkyState = 0x100;
	inline constexpr std::uint64_t kOffMcState = 0x200;
	inline constexpr std::uint64_t kOffOverlayCtl = 0x300;
	inline constexpr std::uint64_t kOffOverlaySlotHdr = 0x340;  // 3 x 0x40
	inline constexpr std::uint64_t kOffWaterGrid = 0x400;       // Skyrim -> MC, see WaterGrid
	inline constexpr std::uint64_t kOffInputRing = 0x1000;
    inline constexpr std::uint64_t kOffInventory = 0x11200;
	inline constexpr std::uint64_t kOffCollisionRing = 0x20000;
	inline constexpr std::uint64_t kCollisionRingBytes = 32ull << 20;
	inline constexpr std::uint64_t kOffOverlayPixels = kOffCollisionRing + kCollisionRingBytes;
	inline constexpr std::uint32_t kMaxOverlayW = 3840;
	inline constexpr std::uint32_t kMaxOverlayH = 2160;
	inline constexpr std::uint64_t kOverlaySlotBytes = std::uint64_t(kMaxOverlayW) * kMaxOverlayH * 4;
	inline constexpr std::uint32_t kOverlaySlots = 3;
	inline constexpr std::uint64_t kOffActorTable = 0x12000;   // Skyrim -> MC, see ActorTable
	inline constexpr std::uint64_t kOffEventRing = 0x17000;    // MC -> Skyrim, see McEvent
	inline constexpr std::uint64_t kOffWorldEntities = 0x1C000;  // MC -> Skyrim, see WorldEntities
	inline constexpr std::uint64_t kOffRenderRing = kOffOverlayPixels + kOverlaySlotBytes * kOverlaySlots;
	inline constexpr std::uint64_t kRenderRingBytes = 64ull << 20;
	// Keep movement bodies separate from weapon targets. One actor can have many OC elements.
	inline constexpr std::uint64_t kOffActorBodies = kOffRenderRing + kRenderRingBytes;
	inline constexpr unsigned kMaxActorBodies = 512;
	struct ActorBody {
		std::uint32_t formId, pad;
		float x, y, z, radius, height;
		std::uint32_t reserved;
	};
	static_assert(sizeof(ActorBody) == 32);
	struct ActorBodies {
		std::uint32_t seq, count;
		std::uint8_t pad[0x40 - 8];
		ActorBody bodies[kMaxActorBodies];
	};
	static_assert(sizeof(ActorBodies) == 0x40 + 32 * kMaxActorBodies);
    inline constexpr std::uint64_t kOffPlatforms = kOffActorBodies + sizeof(ActorBodies);
    inline constexpr unsigned kMaxPlatforms = 50, kMaxPlatformTris = 8192;
    struct PlatformRecord {
        std::uint32_t id, flags, first, count;
        double x, y, z;
        float matrix[9]; // row-major linear transform of local vertices, in blocks
        float yaw;
    };
    static_assert(sizeof(PlatformRecord)==80);
    // Triangle storage is declared below ColTri; reserve an append-only mapping region.
    inline constexpr std::uint64_t kPlatformBytes = 0x40 + kMaxPlatforms*80 + kMaxPlatformTris*40;
	inline constexpr std::uint64_t kOffCoopControl = kOffPlatforms + kPlatformBytes;
    inline constexpr std::uint64_t kOffCoopStatus = kOffCoopControl + 64;
    inline constexpr std::uint64_t kOffCoopPlayers = kOffCoopControl + 128;
    inline constexpr std::uint64_t kMappingBytes = kOffCoopControl + 1024;
    // ShipwrightOnline session, written by Minecraft. role: 0 none, 1 host, 2 guest.
    // A host's port is 0: SoH starts OOTServer itself and reports the port in CoopStatus.
    // A guest's port is the local Minecraft relay that tunnels to the host's OOTServer.
    enum : std::uint32_t { kCoopNone = 0, kCoopHost = 1, kCoopGuest = 2 };
    enum : std::uint32_t { kCoopStory = 1, kCoopMmo = 2 };
    struct CoopControl {
        std::uint32_t seq, role, port, epoch;
        char key[40];
        std::uint32_t mode, reserved;
    };
    static_assert(sizeof(CoopControl)==64);
    // Written by SoH. state: 0 idle, 1 waiting for a loaded save, 2 in the party, 3 failed, 4 connecting.
    enum : std::uint32_t { kCoopIdle = 0, kCoopWaitingForSave = 1, kCoopInParty = 2, kCoopFailed = 3, kCoopConnecting = 4 };
    struct CoopStatus {
        std::uint32_t seq, epoch, state, serverPort;
        std::uint32_t reserved[12];
    };
    static_assert(sizeof(CoopStatus)==64);
    // Written by Minecraft: this player's online nickname and the remote players Minecraft draws as Steve.
    inline constexpr unsigned kMaxCoopNames = 16, kCoopNameBytes = 32;
    struct CoopPlayers {
        std::uint32_t seq, steveCount;
        char self[kCoopNameBytes];
        char steve[kMaxCoopNames][kCoopNameBytes];
    };
    static_assert(sizeof(CoopPlayers) == 8 + 32 + 16 * 32);

	// ---- header @0x0 ------------------------------------------------------------------------
	struct Header
	{
		std::uint32_t magic;
		std::uint32_t version;
		std::uint32_t skyrimPid;
		std::uint32_t mcPid;
		std::uint64_t skyrimHeartbeatMs;  // GetTickCount64() at last Skyrim frame
		std::uint64_t mcHeartbeatMs;      // GetTickCount64() at last MC frame
	};
	static_assert(sizeof(Header) == 0x20);

	// ---- Skyrim -> MC state @0x100 (seqlock: seq odd while writing) -------------------------
	enum SkyFlags : std::uint32_t
	{
		kSkyInGame = 1u << 0,    // a save is loaded and the player exists
		kSkyMenuOpen = 1u << 1,  // a Skyrim menu owns input; MC should drop held keys
		kSkyLoading = 1u << 2,   // loading screen / cell transition in progress
		kSkyNativeCamera = 1u << 3, // keep Zelda's fixed view and always export the avatar
		kSkyNativePlayer = 1u << 4, // Zelda controls; Minecraft follows the native player pose
        kSkyCrawling = 1u << 5, // Render and size Steve prone during a native crawlspace traversal
        kSkyEnemyMovement = 1u << 7, // original enemy freeze/grab/knockback owns position
        kSkyVaulting = 1u << 6, // Smooth ledge traversal; retain Minecraft view and pose
        kSkyLinkControl = 1u << 8, // F8 native Link mode: mirror position, retain Link's model
        kSkyHookshotMovement = 1u << 10,
        kSkyCucco = 1u << 11, // Live native Cucco carried by this player; Minecraft applies original descent.
        kSkyRiding = 1u << 9, // Native Epona owns movement; Steve sits on the native rider anchor.
	};

	// Skyrim's water (lakes, rivers, the sea) around the player, for Minecraft to treat as its own
	// water: swimming, floating, drowning. Seqlock like SkyState.
	inline constexpr std::uint32_t kWaterGridSize = 16;
	inline constexpr float         kNoWater = -1.0e30f;

	struct WaterGrid
	{
		std::uint32_t seq;
		std::int32_t  originX, originZ;  // Minecraft block column of surface[0]
		std::uint32_t worldId;           // as in SkyState
		float         surface[kWaterGridSize * kWaterGridSize];  // [z * size + x]: MC y of the water surface; kNoWater: none
	};
	static_assert(sizeof(WaterGrid) <= 0xC00);

	struct SkyState
	{
		std::uint32_t seq;
		std::uint32_t flags;           // SkyFlags
		std::uint32_t worldId;         // worldspace FormID (exterior) or cell FormID (interior)
		std::uint32_t collisionEpoch;  // bumps on world change; MC drops all collision data
		double        posX, posY, posZ;  // Skyrim player feet, MC coords
		float         yaw, pitch;        // authoritative look (MC degrees)
		std::uint32_t teleportSeq;       // MC teleports its player to pos when this changes
		std::uint32_t viewportW, viewportH;
		float         gameHour;
        float health, maxHealth; // Same hearts as Zelda (16 native units = 2 MC points).
        std::uint32_t healthRevision, healthSession;
        double healthDeltaBaseline; // Server delta already incorporated by the host.
        float riderYaw; // Epona body facing, independent of the Minecraft look direction.
	};
	static_assert(sizeof(SkyState) == 0x60);

    // Native save inventory. The path names local assets; no models are redistributed.
    inline constexpr unsigned kItemCount = 160;
    struct InventoryState {
        std::uint32_t seq, session, revision, flags;
        std::uint32_t selectedItem, age, dungeon, equipment;
        std::uint32_t upgrades, questItems, rupees, magic;
        std::uint16_t counts[kItemCount];
        std::uint8_t slots[24];
        std::uint8_t ammo[16];
        std::uint8_t dungeonItems[20];
        std::int8_t dungeonKeys[20];
        char assetDirectory[1024];
        std::uint8_t buttonItems[4], cButtonSlots[4];
        std::uint32_t consumeAck, reserved;
        char profileKey[36]; // 32 hex digits + NUL; durable Zelda save identity, no paths
    };
    static_assert(sizeof(InventoryState)==1524);
    static_assert(kOffInventory + sizeof(InventoryState) <= kOffActorTable);

	// ---- MC -> Skyrim state @0x200 (seqlock) ------------------------------------------------
	enum McFlags : std::uint32_t
	{
		kMcInWorld = 1u << 0,
		kMcScreenOpen = 1u << 1,  // an MC GUI screen (inventory, chat, ...) is open
		kMcOnGround = 1u << 2,
		kMcSneaking = 1u << 3,
		kMcSprinting = 1u << 4,
		kMcDead = 1u << 5,
		kMcSwimming = 1u << 6,
		kMcFlying = 1u << 7,
        kMcShield = 1u << 8, // A usable Minecraft shield is in either hand.
        kMcBlocking = 1u << 9,
        kMcClimbing = 1u << 10,
		kMcDebugOverlay = 1u << 11,
        kMcZeldaUse = 1u << 12, // held right click on an original Zelda item
        kMcRideForward = 1u << 13, kMcRideBack = 1u << 14,
        kMcRideLeft = 1u << 15, kMcRideRight = 1u << 16, kMcRideAction = 1u << 17,
        kMcMarketReDeadFreeze = 1u << 18,
        kMcHovering = 1u << 19, // Equipped Hover Boots currently support Steve; reset native fall distance.
        kMcInWater = 1u << 20, // Any Minecraft water contact, independent of swimming pose.
	};

	struct McState
	{
		std::uint32_t seq;
		std::uint32_t flags;          // McFlags
		double        x, y, z;        // interpolated feet position (MC coords)
		float         yaw, pitch;     // MC rotation (degrees)
		float         eyeHeight;      // blocks above feet
		float         sensitivity;    // MC mouse sensitivity option (0..1)
		std::uint32_t teleportAck;    // last SkyState::teleportSeq applied
		std::uint32_t guiScale;
		std::uint64_t frameCounter;
		float         fovDeg;         // effective vertical FOV (includes sprint / fluid modifiers)
		float         bobPhase;       // MC walk-bob phase (interpolated walk distance); 0 if bobbing is off
		float         bobAmount;      // MC walk-bob amplitude
		float         health;        // current Minecraft health
		double        eyeX, eyeY, eyeZ;  // MC camera position (interpolated, includes sneak eye lerp)

		// Raw 20 Hz physics ticks, so Skyrim can interpolate on its own frame clock exactly like
		// Minecraft's renderer does with partial ticks (no judder from the two games' frame phase).
		std::int64_t tickQpc;             // QueryPerformanceCounter at the (remainder-corrected) tick
		double       prevX, prevY, prevZ;  // feet at the previous tick
		double       curX, curY, curZ;     // feet at the latest tick
		float        tickEyeO, tickEye;      // Camera's smoothed eye height, previous/latest tick
		float        walkDistO, walkDist;    // walk-bob phase inputs
		float        bobO, bob;              // walk-bob amplitude inputs
		float        tickMs;                 // milliseconds per tick (50 unless /tick rate changed)
		float         maxHealth;     // Minecraft maximum health

		// Minecraft's camera (F5): 0 first person, 1 third person behind, 2 third person in front
		// (looking back at the player). cameraDistance is how far Minecraft's camera sits from
		// the eye, after its own zoom collision (Minecraft blocks and Skyrim's triangles).
		std::uint32_t cameraMode;
		float         cameraDistance;
        double healthDelta; // Cumulative server damage/healing; native writes are excluded.
        std::uint32_t healthSession, healthRevision;
        std::uint32_t platformId, reserved; // Stable native platform supporting Minecraft feet; zero when detached.
	};
	static_assert(sizeof(McState) == 0xE0);
	static_assert(sizeof(McState) <= 0x100);

	// ---- overlay triple buffer @0x300 --------------------------------------------------------
	// state: bits 0-1 = index of the "middle" slot, bit 2 = middle holds an unread frame.
	// Writer (MC) renders into its private back slot, then xchg(state, back | kDirty) and keeps
	// the returned index as its new back slot. Reader (Skyrim) does xchg(state, front) only when
	// the dirty bit is set and keeps the returned index as its new front slot.
	inline constexpr std::uint32_t kOverlayDirty = 1u << 2;

	struct OverlayCtl
	{
		std::uint32_t state;
		std::uint32_t pad;
		std::uint64_t framesPublished;
	};

	struct OverlaySlotHdr
	{
		std::uint32_t width;
		std::uint32_t height;
		std::uint32_t flags;  // bit0: rows are bottom-up
		std::uint32_t pad;
		std::uint64_t frameId;
		std::uint8_t  reserved[0x40 - 0x18];
	};
	static_assert(sizeof(OverlaySlotHdr) == 0x40);

	// ---- input ring @0x1000 (Skyrim produces, MC consumes) ----------------------------------
	inline constexpr std::uint32_t kInputRingEntries = 4096;  // power of two
	inline constexpr std::uint64_t kInputRingHeadOff = 0x00;  // u64, written by Skyrim
	inline constexpr std::uint64_t kInputRingTailOff = 0x40;  // u64, written by MC
	inline constexpr std::uint64_t kInputRingDataOff = 0x80;

	enum InputType : std::uint16_t
	{
		kInKey = 1,          // code = SDL scancode, a = 1 press / 0 release
		kInMouseButton = 2,  // code = SDL button (1 L, 2 M, 3 R, 4 X1, 5 X2), a = 1 press / 0 release
		kInScroll = 3,       // a = wheel notches * 120 (positive = up)
		kInCursor = 4,       // a, b = absolute cursor position in overlay pixels
		kInText = 5,         // a = unicode code point
		kInReleaseAll = 6,   // release every held key/button (input focus left MC)
		kInHurt = 7,         // Skyrim hit the player: code = HurtKind, a = Skyrim damage * 100, b = attacker FormID, c = HurtFlags
        kInSpinResult = 11, // code = request token; a = accepted level (0 rejects)
        kInDamageShield = 10, // a = durability damage from a native shield bounce
		kInHeal = 9,         // a = Minecraft health points * 100
		kInOpenMenu = 8,     // open Minecraft's pause/options menu
	};

	enum HurtKind : std::uint16_t
	{
		kHurtMelee = 0,
		kHurtProjectile = 1,
		kHurtMagic = 2,
		kHurtOther = 3,
	};

	enum HurtFlags : std::uint32_t
	{
		kHurtBlockedInSkyrim = 1u << 0,
		kHurtPowerAttack = 1u << 1,
	};

	// ---- actor table @0x12000 (Skyrim -> MC, seqlock) ----------------------------------------
	// Nearby Skyrim actors, mirrored in Minecraft as invisible hittable proxy entities.
	inline constexpr std::uint32_t kMaxActors = 256;

	enum ActorFlags : std::uint32_t
	{
		kActorHostile = 1u << 0,    // hostile to the player right now
		kActorDead = 1u << 1,
		kActorEssential = 1u << 2,
		kActorInCombat = 1u << 3,
		kActorSolid = 1u << 4,      // active native body collision with the player
		kActorAttackable = 1u << 5, // active enemy damage collider; NPC bodies are not targets
        kActorHookable = 1u << 6, // native collider can receive a hookshot impact
        kActorHookPullsPlayer = 1u << 7, // requires the original actor pull-player flag as well
	};

	struct ActorRecord
	{
		std::uint32_t formId;
		std::uint32_t flags;       // ActorFlags
		float         x, y, z;     // feet, MC coords
		float         yaw;         // MC degrees
		float         width;       // blocks
		float         height;      // blocks
		float         healthFrac;  // 0..1
		std::uint16_t level;
		std::uint16_t pad;
		char          name[24];    // display name, UTF-8, NUL-terminated (truncated)
	};
	static_assert(sizeof(ActorRecord) == 64);

	struct ActorTable
	{
		std::uint32_t seq;
		std::uint32_t count;
		std::uint8_t  pad[0x40 - 8];
		ActorRecord   actors[kMaxActors];
	};
	static_assert(sizeof(ActorTable) == 0x40 + 64 * kMaxActors);

	// ---- event ring @0x17000 (MC -> Skyrim) ---------------------------------------------------
	inline constexpr std::uint32_t kEventRingEntries = 512;  // power of two
	inline constexpr std::uint64_t kEventRingHeadOff = 0x00;  // u64, written by MC
	inline constexpr std::uint64_t kEventRingTailOff = 0x40;  // u64, written by Skyrim
	inline constexpr std::uint64_t kEventRingDataOff = 0x80;

	enum McEventType : std::uint32_t
	{
        kEvNativeInteract = 6, // Minecraft's Zelda interaction key (native A).
        kEvSpinCharge = 13, // flags: 1 charge/update, 0 cancel; a=server hold ticks; weapon=sword
        kEvZeldaSpin = 12, // formId = token, weapon = sword ItemID, flags = requested level
        kEvNativeVault = 11, // Explicit jump-key request; native validates the entire route
        kEvZeldaItem = 7, // formId=ItemID, flags: 1 equip, 2 use, 4 attack, 8 release; weapon=bottle slot or 255
        kEvZeldaConsume = 8, // formId=weapon item, weapon=transaction; b=session bits; consumes native ammo/magic
        kEvZeldaImpact = 9, // a/b/c=impact in MC space; weapon=original item ID
        kEvNativeInventory = 10, // open Link's actual pause inventory while Minecraft owns control
		kEvHitActor = 1,    // formId, a = MC damage (after MC's own modifiers), b/c = knockback dir x/z (MC), d = knockback strength
		kEvPlayerDied = 2,  // the Minecraft player died: kill the Skyrim player
		kEvExplosion = 3,   // a Minecraft explosion (TNT, creeper, ...): a/b/c = centre (MC coords), d = radius (blocks),
		                    // flags = ExplosionFlags
        kEvKeyBindings = 14, // Minecraft Controls: formId = KeyAction, flags = (type << 16) | code (MC/SDL), 0xFFFFFFFF unbound
		kEvArrowStuck = 4,  // an arrow stuck in a Skyrim actor: formId, a/b/c = where it hit (MC coords), d = flight yaw,
		                    // flags = flight pitch (float bits), weapon = arrow texture (0 plain, 1 tipped, 2 spectral)
		kEvSkillUse = 5,    // the player used a Skyrim skill in Minecraft: formId = Skyrim skill (ActorValue: 9 Block,
		                    // 10 Smithing, 11 Heavy Armor, 12 Light Armor), a = uses (as Skyrim's AdvanceSkill counts them)
	};

	enum ExplosionFlags : std::uint32_t
	{
		kExplosionZeldaBomb = 1u << 0, // TNT: also set off an original Zelda bomb blast there
	};

	// Rebindable SoHCraft controls (Minecraft Controls > Key Binds > SoHCraft).
	enum KeyAction : std::uint32_t
	{
		kKeyInteract = 0,      // G: Zelda interactions, pick up, talk, cancel ocarina
		kKeyInventory = 1,     // J: Link's inventory
		kKeyToggleControl = 2, // F8: switch between Zelda and Minecraft control
		kKeyMinecraftMenu = 3, // F10: Minecraft pause menu / close a Minecraft screen
		kKeyActionCount = 4,
	};
	inline constexpr std::uint32_t kKeyUnbound = 0xFFFFFFFFu;

	enum HitFlags : std::uint32_t
	{
		kHitCritical = 1u << 0,
		kHitProjectile = 1u << 1,
		kHitSweep = 1u << 2,
		kHitFire = 1u << 3,
        kHitZelda = 1u << 4, // weapon is an original ItemID, preserving damage-table effects
	};

	// What landed a kEvHitActor (Skyrim plays that weapon class's impact effect and sounds).
	enum HitWeapon : std::uint32_t
	{
		kWeaponUnarmed = 0,
		kWeaponBlade = 1,   // swords
		kWeaponAxe = 2,
		kWeaponBlunt = 3,   // maces, pickaxes, shovels, hoes, anything else held
		kWeaponPierce = 4,  // tridents, spears
		kWeaponArrow = 5,   // arrows and other projectiles
	};

	struct McEvent
	{
		std::uint32_t type;
		std::uint32_t formId;
		float         a, b, c, d;
		std::uint32_t flags;
		std::uint32_t weapon;  // HitWeapon for kEvHitActor
	};
	static_assert(sizeof(McEvent) == 32);

	// ---- world entities @0x1C000 (MC -> Skyrim, seqlock) -------------------------------------
	// Minecraft things Skyrim draws itself each frame (arrows, dropped items, block cracks) + the
	// block outline.
	inline constexpr std::uint32_t kMaxWorldEntities = 160;

	enum WorldEntityKind : std::uint32_t
	{
		kWeArrow = 1,    // uv[0]: the arrow's item icon
		kWeItem = 2,     // dropped/thrown item: a flat sprite (uv[0]) turning about the vertical
		kWeTrident = 3,  // uv[0]: the trident's item icon
		kWeBlock = 4,    // dropped block item: a spinning cube of side `scale`, uv[0..2] = side, top, bottom
		kWeCrack = 5,    // block-breaking cracks over the box at (x, y, z) of size ext, uv[0] = crack stage
		kWeShadow = 6,   // a player's or mob's feet at (x, y, z), `scale` wide: its soft contact shadow
	};

	struct WorldEntity
	{
		std::uint32_t kind;        // WorldEntityKind
		std::uint32_t id;          // MC entity id (stable while it exists)
		float         x, y, z;     // MC coords (interpolated at MC's render time)
		float         yaw, pitch;  // MC degrees
		float         scale;
		float         ext[3];      // kWeCrack: box size
		float         uv[3][4];    // atlas rects {u0, v0, u1, v1}
		std::uint32_t tint;        // RGBA8 multiplier for the top face (grass, leaves); 0 = none
	};
	static_assert(sizeof(WorldEntity) == 96);

	struct WorldEntities
	{
		std::uint32_t seq;
		std::uint32_t count;
		std::uint32_t hasSelection;           // draw an outline around the targeted block
		float         selMin[3], selMax[3];   // MC coords
		std::uint8_t  pad[0x40 - 36];
		WorldEntity   entities[kMaxWorldEntities];
	};
	static_assert(sizeof(WorldEntities) == 0x40 + sizeof(WorldEntity) * kMaxWorldEntities);
	static_assert(kOffWorldEntities + sizeof(WorldEntities) <= kOffCollisionRing);

	// ---- render ring (MC -> Skyrim) -----------------------------------------------------------
	// Byte ring like the collision ring. Minecraft ships its own block meshes (built by Minecraft's
	// block renderer: models, tint, AO, lighting) and its block atlas; Skyrim draws them in its own
	// frame so blocks stay locked to the world and are occluded by Skyrim geometry.
	inline constexpr std::uint64_t kRenRingHeadOff = 0x00;
	inline constexpr std::uint64_t kRenRingTailOff = 0x40;
	inline constexpr std::uint64_t kRenRingDataOff = 0x80;
	inline constexpr std::uint64_t kRenRingDataBytes = kRenderRingBytes - kRenRingDataOff;

	enum RenType : std::uint32_t
	{
		kRenPad = 0,
        kRenTerrainReset = 14, // uint32 worldId, generation; invalidates all previous dug sections.
        kRenInventoryAvatar = 13, // RenAvatar layout: standing local skin/equipment portrait, independent of world pose.
		kRenCollision = 12, // RenSolids header + CollisionBox[count], exact section-local block shapes
		kRenAtlas = 1,     // RenAtlas + RGBA8 pixels (w * h * 4), top row first
		kRenSection = 2,   // RenSection + RenVertex[vertexCount] (triangle list); 0 vertices = remove
		kRenClearAll = 3,  // drop every section (world change)
		kRenTexture = 4,   // RenTexture + RGBA8 pixels: an entity texture (player skin, armour, ...)
		kRenAvatar = 5,    // RenAvatar + RenBatch[batchCount] + RenVertex[vertexCount]: the player's
		                   // model this frame; 0 batches = not shown (first person)
		kRenScene = 6,     // RenScene + RenBatch[batchCount] + RenVertex[vertexCount]: every other
		                   // entity and all particles this frame, relative to RenScene's origin
		kRenAtlasRegion = 7,  // RenAtlasRegion + RGBA8 pixels: an animated sprite's current frame
		kRenLights = 8,       // RenLights + RenLight[count]: a section's light-emitting blocks (sent
		                      // after its kRenSection; 0 = none)
		kRenSolids = 10,      // RenSolids + 512-byte bitset (bit x + 16z + 256y): which blocks of a
		                      // section NPCs collide with (sent after its kRenSection; 0 = none)
		kRenDug = 11,         // RenDug + 512-byte bitset (bit x + 16z + 256y): which blocks of a section
		                      // were dug out of Skyrim's world (its geometry there is gone); 0 = none
		kRenRagdoll = 9,      // RenAvatar + RenBatch[] + RenVertex[]: the player's body standing still,
		                      // relative to the feet and facing +Z, split into its parts (RenBatch
		                      // flags bits 8-11: RagdollPart). Sent about once a second while alive;
		                      // Skyrim hangs the parts on its ragdoll when the player dies.
	};

	struct RenSolids
	{
		std::int32_t  sx, sy, sz;  // section coords, as in RenSection
		std::uint32_t count;       // solid blocks (0: none, and no bitset follows)
	};
	inline constexpr unsigned kMaxCollisionBoxes = 32768;
	struct CollisionBox { float minX,minY,minZ,maxX,maxY,maxZ; };
	static_assert(sizeof(CollisionBox)==24);

	struct RenDug
	{
		std::int32_t  sx, sy, sz;  // section coords, as in RenSection
		std::uint32_t count;       // dug blocks (0: none, and no bitset follows)
		std::uint32_t worldId;     // the Skyrim world (SkyState::worldId) the bits belong to
		std::uint32_t pad;
	};
	static_assert(sizeof(RenDug) == 24);

	// What a piece of diggable Skyrim geometry is made of, as the Minecraft block it digs into
	// (ColTri flags bits 8-15). Chosen on the Skyrim side from Havok materials and object types.
	enum DigMaterial : std::uint8_t
	{
		kDigNone = 0,  // not known: stone
		kDigGrass = 1,
		kDigDirt = 2,
		kDigStone = 3,
		kDigCobble = 4,
		kDigSnow = 5,
		kDigIce = 6,
		kDigSand = 7,
		kDigGravel = 8,
		kDigMud = 9,
		kDigOakLog = 10,
		kDigSpruceLog = 11,
		kDigBirchLog = 12,
		kDigPlanks = 13,
		kDigMetal = 14,
		kDigGlass = 15,
		kDigOrganic = 16,
		kDigCloth = 17,
		kDigBone = 18,
		kDigWeb = 19,
		kDigAsh = 20,
		kDigBedrock = 21,  // Minecraft only: a few blocks under the land
		kDigMaterialCount
	};

	enum RagdollPart : std::uint32_t
	{
		kPartNone = 0,
		kPartHead = 1,
		kPartBody = 2,
		kPartRightArm = 3,
		kPartLeftArm = 4,
		kPartRightLeg = 5,
		kPartLeftLeg = 6,
		kPartCount = 7,
	};

	struct RenLights
	{
		std::int32_t  sx, sy, sz;  // section coords, as in RenSection
		std::uint32_t count;
	};

	enum LightKind : std::uint8_t
	{
		kLightSteady = 0,
		kLightFlame = 1,  // torches, fire, campfires, candles: flicker
		kLightLava = 2,   // lava, magma: a slow glow
	};

	enum BlockHazard : std::uint8_t
	{
		kHazardNone = 0,
		kHazardFire = 1,   // fire, soul fire, campfires: burns what stands in it
		kHazardLava = 2,   // lava: burns hard
		kHazardMagma = 3,  // magma block: hurts what stands on top of it
	};

	struct RenLight
	{
		std::uint8_t  x, y, z;  // block within the section
		std::uint8_t  level;    // Minecraft light emission, 1-15
		std::uint32_t color;    // RGB8 (r low byte); top byte: LightKind in bits 0-3, BlockHazard in 4-7
	};
	static_assert(sizeof(RenLight) == 8);

	struct RenAtlasRegion
	{
		std::uint32_t x, y, width, height;  // pixels in the combined atlas (kRenAtlas)
	};

	struct RenScene
	{
		double        originX, originY, originZ;  // MC block the positions are relative to
		std::uint32_t batchCount;
		std::uint32_t vertexCount;
	};

	struct RenTexture
	{
		std::uint32_t id;  // 1+, referenced by RenBatch::texture
		std::uint32_t width, height;
		std::uint32_t pad;
	};

	// The player as Minecraft's own entity renderer draws it (skin, armour, held items, cape),
	// posed and animated, with positions in blocks relative to the player's feet: Skyrim puts
	// it at its own interpolated feet position, the one its camera follows.
	struct RenAvatar
	{
		std::uint32_t batchCount;
		std::uint32_t vertexCount;
	};

	struct RenBatch
	{
		std::uint32_t texture;  // 0: the block/item atlas, else a RenTexture id
		std::uint32_t first;    // first vertex
		std::uint32_t count;    // vertices (multiple of 3)
		std::uint32_t flags;    // bit0: translucent (blended, after the solid pass; casts no shadow)
	};

	struct RenAtlas
	{
		std::uint32_t width, height;
	};

	struct RenSection
	{
		std::int32_t  sx, sy, sz;   // section coords (16-block cubes)
		std::uint32_t vertexCount;  // multiple of 3
	};

	struct RenVertex
	{
		float         x, y, z;  // MC coords relative to the section origin (sx*16, sy*16, sz*16)
		float         u, v;     // atlas UV
		std::uint32_t color;    // RGBA8 (tint * ambient occlusion; Minecraft's fixed face shading is left out)
		std::uint32_t light;    // low byte: block light 0-15, next byte: sky light 0-15
		std::uint32_t flags;    // bit0: cutout (alpha test), bit1: translucent, bit2: bilinear texture filtering,
		                        // bit7: whole material texture (0..1 UVs), bits 4-6: face normal as MC Direction ordinal + 1 (0 = none: lit without a normal),
		                        // bit7: whole material texture (0..1 UVs), bit8: decal depth, bit9: backface culling
	};
	static_assert(sizeof(RenVertex) == 32);

	struct InputEvent
	{
		std::uint16_t type;
		std::uint16_t code;
		std::int32_t  a;
		std::int32_t  b;
		std::int32_t  c;
	};
	static_assert(sizeof(InputEvent) == 16);

	// ---- collision ring @0x20000 (Skyrim produces, MC consumes) -----------------------------
	// Byte ring. Every message starts 8-byte aligned with {u32 type, u32 payloadBytes}.
	// A kColPad message means "skip to the start of the ring".
	inline constexpr std::uint64_t kColRingHeadOff = 0x00;  // u64 total bytes written
	inline constexpr std::uint64_t kColRingTailOff = 0x40;  // u64 total bytes consumed
	inline constexpr std::uint64_t kColRingDataOff = 0x80;
	inline constexpr std::uint64_t kColRingDataBytes = kCollisionRingBytes - kColRingDataOff;

	enum ColType : std::uint32_t
	{
		kColPad = 0,
		kColClear = 1,   // payload: u32 epoch
		kColRegion = 2,  // payload: ColRegion + ColBlock[count]
		kColTris = 3,    // payload: ColRegion (count = triangles) + ColTri[count]; sent before kColRegion
	};

	// Exact Skyrim collision triangle (MC space) for the player's smooth collider.
	enum ColTriFlags : std::uint32_t
	{
		kTriStairHelper = 1u << 0,  // Skyrim's invisible stair ramp: walkable, never a wall
		kTriDiggable = 1u << 1,     // ground, rock, trees...: can be dug into (bits 8-15: DigMaterial).
		                            // Its normal faces out of the solid side (winding is outward).
		kTriGhost = 1u << 2,        // a diggable triangle as it was before blocks were dug out of it:
		                            // not collision, only for telling what's inside Skyrim's geometry
		kTriTerrain = 1u << 3,      // the land (a height field)
        kTriClimbable = 1u << 4,    // native ladders/vines; use Minecraft climbing physics
        kTriHookable = 1u << 5,
	};

	inline constexpr std::uint32_t kTriMaterialShift = 8;

	struct ColTri
	{
		float         v[9];
		std::uint32_t flags;
	};
	static_assert(sizeof(ColTri) == 40);
    struct Platforms {
        std::uint32_t seq, worldId, epoch, count, triCount;
        std::uint8_t pad[0x40-20];
        PlatformRecord records[kMaxPlatforms];
        ColTri triangles[kMaxPlatformTris];
    };
    static_assert(sizeof(Platforms)==kPlatformBytes);

	struct ColMsgHeader
	{
		std::uint32_t type;
		std::uint32_t payloadBytes;
	};

	// Replaces all Skyrim collision inside the inclusive block box [min, max].
	struct ColRegion
	{
		std::int32_t  minX, minY, minZ;
		std::int32_t  maxX, maxY, maxZ;
		std::uint32_t epoch;
		std::uint32_t count;
	};
	static_assert(sizeof(ColRegion) == 32);

	// One block's worth of Skyrim collision as an 8x8x8 occupancy mask.
	// bits[y] bit (z * 8 + x) is sub-voxel (x, y, z), each 1/8 block, in MC axes.
	struct ColBlock
	{
		std::int32_t  x, y, z;
		std::uint32_t pad;
		std::uint64_t bits[8];
	};
	static_assert(sizeof(ColBlock) == 80);
}
