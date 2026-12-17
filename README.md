# SoHCraft 0.3.6 - experimental Windows integration

> **Disclaimer.** SoHCraft is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Nintendo, Mojang Studios, Microsoft or HarbourMasters.
>
> *The Legend of Zelda: Ocarina of Time* is © Nintendo. *Minecraft* is © Mojang Studios / Microsoft. Ship of Harkinian belongs to HarbourMasters, ShipwrightOnline to Luke Graham and ocarina-coop to cranebeaker.
>
> **No Nintendo game files are included.** Each player needs their own legally obtained copy of Ocarina of Time: Ship of Harkinian extracts `oot.o2r` from your own ROM, and SoHCraft's setup copies it from your own SoH installation. Each player also needs their own Minecraft Java account.
>
> SoHCraft's own code is under the MIT license (see [LICENSE](LICENSE)); everything else keeps its own terms.
>
> Use at your own risk. Back up your saves and worlds.

**Getting SoHCraft.** Download `SoHCraft-Windows.zip` from the [latest release](https://github.com/Shqn3/SoHCraft/releases/latest) and follow `START-HERE.txt` inside it. The zip contains the game, the co-op server, the Minecraft mod and setup; you still need your own Ship of Harkinian 9.2.3 installation with your own ROM, Prism Launcher and a Minecraft account. The game and co-op server in the zip are built from Ship of Harkinian, ShipwrightOnline and ocarina-coop code; their source with SoHCraft's changes is the `sohcraft` branch of [Shqn3/ocarina-coop](https://github.com/Shqn3/ocarina-coop/tree/sohcraft) (see [Build from source](#build-from-source)). This repository has the Minecraft mod, the setup scripts, the tests and the documentation.

**Support SoHCraft.** If you enjoy it, you can buy me a coffee on [Ko-fi](https://ko-fi.com/shqne). Thank you!

Version 0.3.6 makes rocks solid, turns Minecraft TNT into a Zelda bomb blast and makes SoHCraft's own keys rebindable:
- **Rocks and other props are solid.** Steve now bumps into the same props that block Link: small rocks, silver rocks, bombable boulders, hammer rocks, pots, bushes, gossip stones, signs, torches and the like. Only resting props count; a prop being carried or thrown never pushes Steve. You can still pick them up with your interact key.
- **TNT works like a Zelda bomb.** When lit TNT or a TNT minecart explodes in a Zelda area, the original Ocarina of Time bomb blast goes off at the same spot, sized to the TNT's radius. It breaks bombable boulders and cracked walls, hurts enemies and sets off whatever a bomb sets off, with the original fireball, shockwave, flash, sound and camera shake. Minecraft's own explosion still hurts Steve, so the Zelda blast leaves Link alone and you only take damage once. Creepers and other explosions are unchanged.
- **Rebindable keys.** Open **Options > Controls > Key Binds** and scroll to **SoHCraft**: *Zelda interact / pick up / talk* (G), *Link's inventory* (J), *Switch Zelda / Minecraft control* (F8), *Minecraft pause menu* (F10) and *Charge spin attack* (R, moved here from Gameplay). Keyboard keys and mouse buttons (including the side buttons) work. The game picks up a change within a few seconds. F8, F10, F11 and Escape can't be chosen from the Controls screen because the game keeps them; use **Reset** to go back to F8/F10. Zelda's own pause-menu keys (WASD, 1-3, Q, E, Enter) and ocarina notes (1-5) stay as they are.

The game (`soh.exe`) and the Minecraft mod both changed: update both. An older game ignores the new mod's TNT and key messages, so mixing versions keeps the old behaviour. Online play is unaffected; players on 0.3.3 to 0.3.5 can still play together with 0.3.6.

Version 0.3.5 adds footstep sounds for Steve on Zelda terrain. He uses Link's own stepping sounds for the ground under him (grass, dirt, stone, wood, sand, shallow water, and iron boots), one per Minecraft stride: quieter when sneaking, louder when sprinting. On blocks placed in Minecraft, Minecraft's own step sounds play instead. Only the game changed; players on 0.3.3 and 0.3.4 can still play online together.

Version 0.3.4 ties the Story Co-op team save to the Zelda file the host loads. Before, the team save was named after the host's co-op key alone, so a brand-new file hosted on the same PC got the old team's items and progress merged back in. Now a new (or deleted and recreated) file starts a fresh team, and loading the same file again continues its team. Only the host's game changed; players on 0.3.3 can still join.

Version 0.3.3 shares the Forest Temple elevator in online co-op: every player sees it at the same height, and anyone can ride it or call it to their floor. Each game still runs the elevator itself and tells the others when it starts moving, so a player is never left unable to use it. Every player needs 0.3.3.

Version 0.3.2 fixes bugs found playing online co-op:
- Other players stay Steve while they climb, play the ocarina or watch a cutscene. Only F8 Link control shows a player as Link to the others.
- A Steve player's shadow follows them, and their online name tag is gone (Link-mode players keep theirs above Link's head).
- Sun's Song played where time stands still (the Market, for example) also switches day and night for other players in the same place.
- Minecraft's mouse sensitivity slider now applies.
- Co-op plays your normal save files in `Game/Save`; nothing goes to `Game/CoopSaves` any more.
- If Link fails to spawn when an area loads, the game spawns him and logs why instead of crashing. This happened once after the Forest Temple blue warp and couldn't be reproduced.

Every player needs 0.3.2.

Version 0.3.1 fixes two bugs. Zelda's pause menu is no longer covered by Steve's held item and the Minecraft hotbar. In online co-op the time of day now follows vanilla rules again: it stands still in the Market, houses and dungeons and runs in the field. Sun's Song works and changes the time for every player. Each player's game runs the normal Zelda clock and the host's server shares it (see "Time of day" below). Native, server and Fabric must update together, and every player needs 0.3.1; a 0.3.0 player is told to update when joining.

Version 0.3.0 replaces Anchor with **online co-op built on ShipwrightOnline and its Story Co-op mode (ocarina-coop)**. `/sohcraft host` now gives a choice of **Story Co-op** (one shared playthrough: items, songs, story flags, cutscenes and time travel together) or **MMO** (everyone keeps their own save in a shared, live world). Enemies, bosses and many other actors are now synchronized between players. The native game is rebuilt on the ocarina-coop source (a newer Ship of Harkinian 9.2.3 development build), uses bridge protocol 38, and only offers OpenGL. Native and Fabric must update together, and every player needs 0.3.0.

Version 0.2.48 removes the free Minecraft starter and builder kits: Steve now starts with an empty inventory and no armor. Only the Minecraft mod changed; the native game is the same as 0.2.48 and still uses protocol 37.

Version 0.2.47 fixes water/web fall protection and burning-stick web contact, repairs Minecraft spawn eggs on Zelda terrain, and uses the original Zelda charge/spin effects. Native and Fabric use protocol 37 and must update together.

SoHCraft connects a real Minecraft Java client to Ship of Harkinian (the ocarina-coop/ShipwrightOnline build of SoH 9.2.3). It adapts chasmlol's MIT-licensed SkyCraft Fabric mod and shared-memory protocol, with a new SoH adapter and native block renderer.



This is an experimental building and combat integration. It is not a complete port of SkyCraft, and is not an official Harbour Masters, Mojang, or SkyCraft release.



## Empty starting inventory

Steve no longer receives free Minecraft items. Joining the mirror world, a new Zelda save file and a multiplayer guest all start with an empty inventory, empty armor slots and no offhand shield. The old starter kit (diamond sword/pickaxe, bow, arrows, food, planks, torches, shield) and builder kit (iron armor, building blocks, ladders, lanterns, water bucket, golden apples) are gone.

Items that a save's inventory already holds are kept; this only affects inventories that start fresh. Zelda's B/C items and shield still mirror into the hotbar from the current Zelda file. Use `/clear` in Minecraft chat (T) to empty an existing inventory.

## Water, webs, spawn eggs and sword spins

Original Zelda water and floor webs absorb falls, including landing on the submerged floor. Minecraft-placed water does too. Ordinary dry landings retain Zelda's damage rules. Aim a burning Deku Stick toward a web; its tip follows your view and stops on the original collision surface. Floor and wall webs use their original burn effects, switches and removal.

Spawn eggs work on original Zelda terrain. Spawned Minecraft mobs use its exact collision and wait during terrain loading. Natural random spawning remains disabled in the mirror world.

Hold and release **R** with an equipped Zelda sword for the charge/spin attack. The original Zelda actor supplies the charge glow, spin, sounds, lighting, hitbox and magic cost. Changing items cancels charging. Charged reach follows the original sword; Minecraft mobs can also be hit. The key can be changed in Minecraft Controls.

## Mining original Zelda terrain

In Minecraft mode, open **F10 > Mods > SoHCraft > configuration sliders icon > Terrain mining...**. Turn **Mine Zelda terrain** ON, close the menus, then hold the normal attack/mining button while aiming at original ground or scenery. Mining uses Minecraft tools, material speeds, sounds, drops and visible breaking cracks. Holding attack repeats the normal hand/tool swing in first and third person; the normal Minecraft punch packet also updates the server animation. Holes have visible Minecraft-material sides and floors, and both games use the excavated collision.

Mining is **OFF by default** in new Minecraft mirror worlds. The host controls this setting for the world; connected guests receive it. Turning it OFF stops further digging and keeps existing holes. **Reset mined Zelda terrain** restores all original terrain mined in that Minecraft world, including saved chunks that load later. It preserves the ON/OFF choice and all separately placed Minecraft blocks. A player inside restored ground is moved to the nearest original floor above them through the normal teleport path. The setting and holes save with the Minecraft world. Original Zelda assets and saves are never rewritten by mining or reset.

Only static original scene geometry is mineable. Native actors, moving platforms, doors, puzzles and their scripts retain their original behavior. Explosions do not excavate original Zelda terrain. Mining scenery can expose unloaded space or bypass a progression route; use reset to restore it. TNT also sets off an original Zelda bomb blast (see 0.3.6). This experimental feature has not been tested in every room or a public two-PC session. Native masks are bounded to 512 sections in the current scene.

## Your Minecraft character in Zelda's inventory

In Minecraft/Steve mode, open Zelda's inventory with **J** and use **Q/E** to reach **Equipment**. The character preview shows your actual Minecraft skin, armor, main-hand item and offhand item instead of Link. It uses a standing pose, its own framing and neutral lighting; looking around, crouching, swimming or riding does not tilt the portrait. Both child and adult saves and first/third-person gameplay use this preview.

Equipment changes refresh while the menu stays open. **F8** native Link mode retains Zelda's original Link preview. If Minecraft or its portrait is unavailable, the original preview is the fallback. Zelda equipment selection, inventory ownership, saved item-view sliders and your skin settings keep their existing controls.

## Iron Boots and Hover Boots

Open Zelda's inventory with **J**, use **Q/E** to reach the equipment page, select boots with **WASD/arrow keys**, press **Enter**, then close with **J**. The boots must already be owned in that Zelda save. They do not occupy Minecraft inventory or armor slots.

- **Iron Boots:** slower walking on land, sinking in water, upright movement along the bottom and resistance to water currents. Holding Space cannot swim upward while they are equipped. Equip normal boots to swim upward again. The **Zora Tunic** still supplies underwater breathing; Iron Boots alone do not.
- **Hover Boots:** reduced traction and up to **19 Minecraft ticks (about 0.95 seconds)** of support after leaving solid ground. Then normal falling resumes. Landing recharges them; equipping them in midair does not. Removing them immediately ends support. Upward jumps consume the same brief timer and keep their normal ascent.
- **Kokiri Boots:** ordinary Minecraft movement. Each multiplayer player uses their own Zelda equipment. Native Link controls keep the original game's boots behavior.

Support resets Zelda's fall-distance tracking while active; a fall after hover expiry can still hurt. Iron Boots apply to both original Zelda water and Minecraft water. These are movement effects, without permanent potion/attribute changes or replacement boot armor. Hover Boots do not provide sustained flight or underwater hovering. See TESTING.md for the isolated gameplay checks and remaining combinations.

## Cucco slow fall

Use **G** to pick up a Zelda Cucco. While carrying it, Steve falls at OoT's original slow descent rate and lands without fall damage. Jumping upward and horizontal steering retain their Minecraft controls. **G** releases/throws the Cucco through Zelda's normal carry controls; normal falling resumes immediately, and the remaining fall can cause Zelda fall damage.

The effect follows the actual live, player-parented native Cucco. It does not come from selecting the Pocket Cucco trade item or holding another carried object, and it does not leave a Minecraft potion effect behind. Link's original controls retain their native behavior. Both local and server movement use the carrier's own bridge state, including multiplayer guests. Friends should update to the same version too.

## Steve during native actions and cinematics

Minecraft mode keeps Steve selected through vaults, hookshot pulls/recovery, falls, native messages, cinematics and loading-zone handoffs. Temporary input locks, focus changes and teleport acknowledgements no longer select Link's body or camera. Zelda still owns movement while its native actions run; the existing collision/terrain readiness checks still gate Minecraft movement afterward.

Ordinary action handoffs retain Steve's first/third-person camera. Fixed-camera areas and actual native messages/cinematics keep Zelda's camera and show Steve in Link's position. A Steve mesh stays ready even in first person, updating at 20 Hz while hidden and at the rendering rate while visible. **F8** still deliberately switches to the original Link controls and model, and switches back to Steve. A disconnected Minecraft process retains the native fallback.

The native narrow-fence vault, original hookshot post/pull, Skulltula token/message, timed native subcamera and Kakariko-to-Hyrule Field exit are verified with both games linked. This does not add exact Zelda skeletal animations to Steve or verify every story cinematic, death sequence, entrance or public multiplayer combination.

## Vaulting onto narrow fences

Crouch and Space can be pressed together, and a short Space tap also works. A valid grounded ledge request briefly waits for Minecraft to acknowledge crouch before deciding between a vault and an ordinary jump. This avoids jumping away from the ledge before the crouch state reaches SoH. Menus, focus changes and scene/control handoffs cancel a pending request.

Approach a climbable ledge, face it, **crouch and press Space**. Narrow native fence tops now accept a centered landing, so adult Steve can climb the original Kakariko fences that Link's ledge probe accepts. The old landing check required support under every edge of Steve's body and could place his feet beyond a thin fence, making these ledges appear too high.

The vault retains Link's original grounded ledge reach for each age (adult 111 native units; child 71). It requires an actual supporting floor and checks the whole motion for walls, ceilings and actors. It does not add unrestricted climbing or reproduce every native midair ledge grab. Broad ledges keep their existing preferred landing position. Standing and walking along the tested fence tops works after the vault, with Link hidden and attached to Steve.

## Native fences, webs and Link attachment

Steve now receives native surfaces according to OoT's **player/entity collision** flag. Fences and burnable wall webs that ignore projectiles still block Steve when they block Link. Burned or removed dynamic webs lose their Minecraft collision through the existing actor stream. Link's cached previous position also follows Steve while Minecraft controls movement, preventing native background checks from repeatedly pulling Link toward an earlier obstruction or position.

The fence behind Kakariko's windmill, movement away afterward and the original exit to Hyrule Field are checked with both games linked. The original Deku Tree wall-web actor is checked before and after its native burn/removal sequence. Existing crouch/vault controls and reach remain the same.

## Picked-up Bomb Flowers

Use **G** to pick up a Bomb Flower through Zelda's normal interaction. Once it is above Steve's head, **right-click throws it**, even while standing still. **Crouch + right-click places it at Steve's feet**. These are the same release controls as an inventory bomb; another selected item, an empty hand or an offhand shield does not take priority over the carried bomb. Release the button before the next action: holding a click does not auto-throw or draw an extra bomb.

Flowers keep Zelda's original strength requirement, fuse, physics, explosion and plant regrowth, and do not spend bomb inventory ammo. Bombchus keep their original ground deployment.

## Original Goron sword models

Biggoron's Sword and the intact Giant's Knife now use the original held 3D blade, pommel and emblem from your local SoH assets in first person, third person, inventory previews and dropped-item views. Link's hand/gauntlet geometry is excluded. The intact knife no longer selects the broken inventory icon; the separate broken sword item retains its original broken model. Existing item-view sizes, offsets and rotations remain saved under the same item keys.

## Minecraft inventories per Zelda save

Each Zelda save now has its own Minecraft inventory, armor, offhand, ender chest and XP. Loading another file saves the current bag and restores that file's bag. A new file starts with an empty Minecraft inventory; it does not inherit another file's collected Minecraft items. Returning to the same file restores its bag across game restarts. Replacing a deleted Zelda slot creates a fresh profile. Normal and co-op save branches are separate.

On the first launch after updating, **the first Zelda file you load keeps your existing Minecraft inventory**. Load the file that those items belong to first. Later files start separately. Zelda items still mirror the currently equipped B/C items and shield from that file.

Profiles are stored inside the Minecraft mirror world at `minecraft/saves/SoHCraft/data/sohcraft-inventories/<player-UUID>.json`, using a stable identifier from the Zelda file slot, its creation time, quest/seed and normal/co-op branch. Back up the entire Minecraft world along with your Zelda saves. Multiplayer profiles are stored per player in the host's mirror world; no local save paths or game assets are sent to friends. If a profile cannot be read or saved, the game retains the existing inventory and reports the error instead of overwriting it.

Mining placed Minecraft blocks now shows the normal progressive crack texture in SoH, using the block's model and Minecraft's local/remote mining progress. Cancelling or finishing the break removes the overlay.

## Sending SoHCraft to a friend

Send **SoHCraft-Windows.zip**, then have your friend extract the entire ZIP and follow **START-HERE.txt**. They install/open [Prism Launcher for Windows](https://prismlauncher.org/download/windows/), sign in with their own Minecraft Java account, and prepare their own working SoH 9.2.3 assets. Double-click **Setup.cmd** in the extracted SoHCraft folder. The wizard asks for their Prism executable/data folder and source SoH folder, creates a separate `Game` installation and writes launcher paths for their PC. **Play.cmd** starts it afterward. The package contains the native executable, runtime DLLs, this build's `soh.o2r` and extractor assets, OOTServer, the SoHCraft mod, Fabric API, e4mc, Mod Menu 21.0.0 and Placeholder API 3.2.0+26.3; Prism downloads Minecraft/Fabric/Java on the first launch.

“Prism not found” means the configured executable is unavailable on that PC. Prism is installed separately. A copied installed `Game/sohcraft-launch.json` can contain paths from the sender's PC. Rerunning Setup.cmd on a matching Game installation repairs those paths without recopying saves. Portable Prism is detected from its executable/data markers; custom locations can be entered. [Folders > Launcher Root](https://prismlauncher.org/wiki/getting-started/data-location/) in Prism opens the correct data directory. [Automatic Java detection/download](https://prismlauncher.org/wiki/getting-started/installing-java/) can be enabled in Prism's Settings > Java.

Share the distributable ZIP rather than your installed Game folder or Prism data. Personal game assets, saves, worlds, Minecraft files and account credentials are excluded. Native/Fabric 0.3.5 use protocol 38; update both together.

## Online co-op: Story Co-op or MMO

Every player runs **SoHCraft 0.3.3 or newer, Minecraft Java 26.3/Fabric, and their own Zelda assets** (Setup.cmd copies `oot.o2r` from their own SoH 9.2.3). The managed Prism package includes the supplied, verified **e4mc 6.2.3+modern** JAR. The host uses Prism's already selected, authenticated Minecraft account.

1. Load a normal Zelda file and start your SoHCraft game as usual. Press **T** in Minecraft mode and enter **/sohcraft host** (Story Co-op) or **/sohcraft host mmo**. Minecraft opens the mirror world to LAN with authentication enabled; e4mc posts a domain in chat.
2. Give your friend that domain. In their running SoHCraft game they press **T** and enter **/join domain.e4mc.link** (or **/sohcraft join <address>**).
3. Chat reports each step: starting the server and party, joining the host's party, then **Online co-op ready**. **/sohcraft status** shows the sharing state, the mode and a clickable copy of your domain. **/leave** returns a guest to their own mirror world. **/sohcraft stop** stops internet sharing; LAN access continues until the host leaves the world.
4. To change mode while hosting, enter **/sohcraft host story** or **/sohcraft host mmo** again. The party switches without a new tunnel and without anyone reconnecting.

**How it connects.** The host's game starts `Game/OOTServer/OOTServer.exe` (the ShipwrightOnline server) on a free local port and connects to it. It accepts connections from the host's own PC only, so there is no firewall prompt and nothing is exposed on the network. Each guest's Minecraft opens a local relay port for their game and carries its connection through the same authenticated Minecraft connection to the host, so there is still no second address, port forwarding or public server. The host's game creates the party and invites everyone who joins; guests accept automatically. Online nicknames are Minecraft usernames. The server stops cleanly (and saves) when the host's game closes, even after a crash.

**Story Co-op** (the default) is one shared playthrough: weapons, items, songs, medallions, stones, heart containers and pieces, magic, upgrades, story flags, Gold Skulltulas, map progress and dungeon keys, switches, chests and cleared rooms. Story cutscenes play for everyone in the same area, and pulling the Master Sword waits until every player has pulled it, then the whole party travels in time. Rupees, ammo, health, bottle contents and the adult trade chain stay per player. The team save lives on the host's PC in `Game/OOTServer/data/story`; keep hosting from the same PC and Minecraft instance to resume it.

**MMO** keeps everyone's own save and progress. The world is still live and shared: enemies, bosses, chests opened by your party, small keys and the time of day. Dungeons reset ten minutes after everyone leaves.

**Time of day** (both modes). Every player's game keeps the vanilla clock. Time stands still in the Market, houses, shops and dungeons; it runs in the field, twice as fast at night, and pauses in menus, text and cutscenes. The host's server shares the clock of whichever player is furthest ahead, so someone waiting in a shop or a menu doesn't hold back the others. A player in a place where time stands still keeps their own time there and picks up the shared time when they leave. Playing **Sun's Song** speeds up time in the field, or switches day and night in places where time stands still. The new time applies to everyone; players in that same frozen place also see day and night switch, the way the song does there. In areas where time runs and the people change between day and night (Kakariko, for example), ShipwrightOnline reloads the area when day turns to night (or back) so everyone sees the same people and enemies.

In both modes Minecraft players, placed blocks, ordinary Minecraft items and Minecraft entities share the host's world as before. Steve players are drawn by Minecraft, also while they climb, play the ocarina or watch a cutscene; their native Link copy and its online name tag are hidden. Players using **F8 Zelda/Link control** appear to the others as ShipwrightOnline's animated Link with their name above them.

**Co-op plays your normal save.** Load a Zelda file before hosting or joining. Co-op progress, including shared Story Co-op progress, is saved into that file in `Game/Save` just like solo play. The host's Story Co-op team save belongs to the file the host loaded: a new file starts a new team. Versions 0.3.0 and 0.3.1 kept co-op copies in `Game/CoopSaves`; that folder is left untouched. Guests must use the same quest type (normal/MQ/randomizer) and, for randomizer, the identical seed/settings.

What was verified for 0.3.1: a new two-client scenario checks frozen Market time, picking up the shared time on the way out, and Sun's Song from the field and from the Market. All of ocarina-coop's scenarios still pass on this build (see TESTING.md).

What was verified for 0.3.0: two real game clients on this build pass ocarina-coop's own two-player test scenarios (connection, party, Story Co-op items, story flags and time travel together), and a live host and guest, each with its own Minecraft, form a Story Co-op party through the Minecraft relay, switch to MMO and back, and the server saves and stops when the host's game closes. A session between two PCs over e4mc, every dungeon and boss, and randomizer seeds have not been played through yet.

Guest joins and native scene changes use a server-authorized Minecraft teleport. Steve stays held until the host acknowledges the destination, Minecraft receives its chunks, and the current native terrain is ready.

A failed connection returns you to your own world without repeatedly retrying a saved join address. Join URLs are checked before leaving your current world. Normal worlds, saves, settings, accounts and other mods are preserved by the managed installer. e4mc opens sharing only when you host or use Minecraft's Open to LAN; merely launching the game does not publish it. Guests do not generally need e4mc for its tunnel, but they do need SoHCraft and their own SoH for this integration.

Join and leave requests now wait until Minecraft finishes submitting chat. If an active connection is displaced onto the title screen, SoHCraft restores its original login screen instead of silently waiting forever without a world. Cancelling a join returns to your own mirror world. Delayed local joins and cancellation are verified; a complete two-PC/e4mc retest is still needed.

## Riding Epona

As adult Steve, approach an available Epona from the side, face her and press **G** to mount. The original age, quest/unlock and scene rules still apply. Use **W** to ride forward, **S** to brake/back up, and **A/D** to steer relative to Epona. **Space** uses her native A action (spur while moving); **G** also uses that action and dismounts when she has stopped. The original carrots, speed, collision and horse animations run in SoH. Mouse look stays free and **F5** selects first/third-person view, with Steve seated in the saddle and Link hidden. Minecraft walking/gravity is suppressed only while native riding owns Steve's position, then restored after dismounting. Minecraft item right-click is suppressed while mounted; use G for the horse action.

This adds local riding compatibility with the original Epona actor. It does not synchronize a shared horse between separate SoH simulations. Public two-PC riding, races, every horse jump/scene transition and horseback archery have not been replayed; use the existing F8 native control fallback for unsupported horse events.

## Castle Town ReDead freezing

In Minecraft mode, press **F10 > Mods**, select **SoHCraft**, then click its **configuration sliders icon**. **Castle Town ReDead freezing** switches ON/OFF and saves immediately. It is **OFF by default**, matching the original ruined Castle Town scene. This option only affects Steve in that scene; ReDeads elsewhere retain their native behavior. SoH's **No ReDead/Gibdo Freeze** cheat overrides it. Close the menu to apply a change. Each instance saves its choice in `minecraft/config/sohcraft-gameplay.json`; no file is needed for the default OFF behavior. Existing item-view adjustments are kept separately.

## Adjusting Zelda item view models

Press **F10** in Minecraft mode, open **Mods**, select **SoHCraft**, then click the **configuration sliders icon** on its entry, then **Item view models...**. Search for an item, choose **First person** or **Third person**, and edit its **Size** and **X/Y/Z offsets** using sliders or the numeric fields. Click **Rotation >** beside item search to edit **X/Y/Z rotation**; **Size / offsets >** returns to the other controls. Switching pages preserves your draft edits. Use **Apply** to save while staying in the editor, or **Done** to save and return. Close the menus to inspect the held item; use **F5** to inspect third person. **Cancel/Escape** discards edits since your last Apply. For a Zelda shield, click **Pose: Held** to switch to **Pose: Blocking** and adjust its raised pose. Held and Blocking each have independent first/third-person size, offsets and rotations; other items only have Held. **Reset this view** resets the selected item/view/pose; **Reset both views** resets both perspectives of the selected pose, preserving the other pose. Apply or Done saves a reset.

Size is a multiplier relative to the existing appearance: **1 = original**, supported range **0.1–4**. Offsets use model units, **16 = one Minecraft block**, supported range **-32–32** on each axis. X/Y/Z follow the local hand axes; positive Y raises the item. X is mirrored for the left hand so an offhand shield adjusts symmetrically. Rotations use **degrees from -180 to 180**, with **0 = original angle**. They rotate around the local hand/grip axes, composed X then Y then Z; the left hand reverses Y and Z rotations to mirror the right hand. Offsets stay on the hand axes when the item rotates. Existing size/offset/rotation settings are preserved for Held. Blocking uses its own bundled raised-shield defaults and does not inherit Held adjustments. Its settings apply immediately when raising the active shield, including the initial blocking delay; lowering it restores Held. The active physical hand is respected for right- and left-handed players, including remote player models. Reset buttons restore size, offsets and rotation for the indicated view(s). Settings cover all 151 Zelda items, including icon-based items. Original materials and reflections remain in use. GUI icons, dropped/placed item display contexts, projectiles, ordinary Minecraft items, hitboxes and weapon reach retain their existing behavior. These are local cosmetic settings; friends use their own settings when drawing held items.

Each managed instance keeps its own **minecraft/config/sohcraft-item-views.json**. Adjustments load on startup and saved edits apply immediately without a texture reload. New installations and missing settings use the bundled edited profiles for ten items. Your existing JSON remains the exact override, so upgrading preserves your personal sliders. Reset buttons restore the bundled transform for that item/view/pose; uncustomized items use their original appearance. Invalid settings fall back to defaults and are backed up before a replacement is saved. The supplied Mod Menu and Placeholder API JARs are included unchanged in the Prism/friend packages. Mod Menu also contains the matching Placeholder API internally; Fabric resolves the standalone and nested copies as one mod. SoHCraft can still render with saved adjustments if Mod Menu is removed, but the editor requires Mod Menu.

## Original Zelda model materials

Version **0.2.23** removes Link's hand/gauntlet from the Minecraft Master Sword model. The native held-sword display list contains both parts; the import recipe excludes only the hand materials. All original sword triangles, textures, UVs and normalized position/scale are retained, so existing item view settings remain valid. This applies to inventory, either hand, first/third person and dropped items. Link's own native model remains intact.

The 3D item meshes and textures come directly from your own local SoH archives. Version 0.2.18 corrects their Fast3D material interpretation: primitive/environment colour blending, both texture tiles and combiner cycles, texture scaling, tile shifts, repeat/mirror/clamp addressing, reflection coordinates generated from the current view, intensity alpha, and opaque/cutout/blended surfaces. Original filtered textures use linear filtering in Minecraft and bilinear filtering in SoH. Ordinary Minecraft textures retain their existing filtering. Material changes retain their display-list order instead of being merged solely by texture name.

The same materials are used in inventory, first/third-person hands, dropped items and the native scene stream. Version 0.2.18 retains full item textures in the native GPU cache and updates reflection coordinates without rebuilding texture crops or display lists on every pose. Triangles split only at texture addressing seams, and fixed UV geometry is cached. This removes the reflective-equipment third-person slowdown from 0.2.17. Original backface culling and decal depth are retained, including the Lens of Truth glass and Mirror Shield emblem. Native reflection generation uses the current camera transform even after Minecraft restores its GPU view stack. Texture colours, alpha, filtering and resolution from the material update remain. No game assets are added to the distributable package.

This is an adaptation of the original item display lists to Minecraft's item renderer, rather than execution of the entire original N64/SoH graphics pipeline. Minecraft item lighting, missing draw-handler colour/matrix setup, animated segmented texture scrolls, arbitrary display-list matrices and unusual shade-dependent combiners can still differ. Three-point filtering is not reproduced in Minecraft. Icon-only items remain flat icons. A fully identical appearance for every effect would require integrating more of the native rendering pipeline.

## Ocarina of Time HUD

Minecraft control now retains the original OoT HUD: hearts, the magic meter, rupees, B/C item icons and ammo, the context action button, dungeon keys and the minimap where the game normally displays them. These use Zelda's live save and scene state, including shared health and native magic costs. Existing SoH HUD placement, colors and visibility settings still apply, along with normal cutscene and inventory behavior.

Minecraft's hotbar, crosshair and overlays remain available with Steve's view. Held items and the hotbar draw below Zelda's HUD, so the shield does not hide the rupee counter or minimap. Minecraft screens and F3 draw above it. The native HUD also stays available in third person and fixed Zelda camera scenes. F1 retains its existing Minecraft-HUD toggle; SoH's own HUD settings control the Zelda elements.

## Sword returns and charged spin attacks

Steve's sword returns now aim Ganondorf's tennis orb at the boss from the orb's current position. The large volley also targets Ganondorf when struck by a Minecraft sword instead of choosing the original random deflection. Phantom Ganon's energy-ball return uses the same current-position aiming correction. Native Link and bottle/shield returns keep their original rules.

With an equipped Zelda sword selected, **hold R and release** to spin. R can be rebound as "Charge spin attack" in Minecraft Controls. Hold at least half a second for a basic spin, one second for a charged spin, or two seconds for a fully charged spin. Charged attacks now use the original Zelda sword glow, expanding spin effect, sound, lighting, hitbox and sword-specific damage category. Charged radius follows the original Kokiri/Master/Biggoron sword reach. Minecraft mobs can also be hit; native targets use the original effect's collider once.

Zelda approves the sword, gameplay state and magic before Minecraft applies its attack. A charged spin spends two native magic; without enough available magic it becomes a basic spin. Short taps do nothing. Changing weapons, shielding, opening a menu or entering a native sequence cancels an ongoing charge; release R before charging again. Right-click retains its shield and item controls. This control applies to each Steve linked to their own SoH.

## Bombs and Bombchus

Right-click once to ready a bomb or Bombchu from its equipped Minecraft mirror. The original explosive stays above Steve's head while Minecraft keeps movement and its selected perspective. Holding that first click does not switch to native Link control or spend another explosive; releasing it keeps the explosive carried. Right-click again to throw a bomb in Steve's facing direction with Zelda's original throwing arc, or to deploy a Bombchu along the ground. Crouch (Shift) while making the second click to place a bomb at Steve's feet instead. G can also release a carried explosive.

The original actors retain native ammo consumption, fuses, explosions, damage and Bombchu surface movement. Spending the last round keeps the equipped Minecraft mirror available so the carried actor can still be released; trying to ready another explosive at zero ammo retains Zelda's original rejection. Fixed OoT cameras keep their existing behavior.

## Native inventory, messages and shields

WASD now navigates Link's J inventory and native dialogue choices. Short menu key taps are retained until Zelda consumes them. Native message prompts accept G, Enter, Space or either mouse button, including when a shield or Zelda tool is equipped. When Zelda opens a message, Minecraft closes its own inventory/screen and releases held movement so the native prompt can be reached. The Gold Skulltula pickup retains its original freeze and releases it when its text closes; the no-freeze enhancement remains supported.

The native shield uses Steve's actual Minecraft blocking state, facing and current standing/crouched size. Its geometry is refreshed before native collision and after hidden Link model drawing; the guard receives frontal attacks before the body, and native projectile ricochets use Steve's facing. Attacks from behind still damage him. Native shield equipment is restored when blocking ends. Steve's hidden native pickup/damage cylinder also stays at his feet at negative dungeon heights.

## Ocarina at the castle moat

After Zelda throws the Ocarina of Time, Steve can collect the submerged ocarina by sinking or swimming close to it. Shift lets Steve sink in the water; sprint-swimming and F8 are not required. Zelda runs its original dive pickup, surfacing, inventory award and item message, then starts the original Song of Time teaching cutscene. Use the usual native-message controls (G, Enter, Space or either mouse button) to advance its text. The item retains its original pickup range and must be approached underwater.

## Moving platforms

Steve now collides with moving OoT geometry through a separate 20 Hz platform stream, rather than waiting for static scenery regions to refresh. Standing on a platform carries his feet through its translation, rotation and scale; jumping, walking off or removing the platform releases support. Both Minecraft player sizes use the same exact surface. Minecraft's integrated server validates movement against the current platform triangles instead of stale geometry.

Steve also sends the identity of his supporting platform to SoH. Zelda refreshes Link's hidden floor contact and marks the platform's player-on-top/above and switch interaction flags, so elevators and other standing-triggered objects retain their native behavior. Collision still applies against surrounding walls, native mob bodies and placed Minecraft blocks while riding. Full platform-by-platform dungeon progression remains unverified.

## Mob collision

Steve's movement now uses the original Zelda body colliders with round horizontal edges and his current child/adult size. Separate body parts retain their gaps. Weapon, shield and hookshot targets are handled independently, so their larger combat bounds no longer enlarge a mob's physical barrier. This fixes the oversized collision around the Club Moblin and other native NPCs/enemies.

## Enemy movement and hookshot targets

ReDead screams, enemy grabs, frozen states and native hit knockback temporarily give Zelda control of Steve's position. The original timer, impulse, gravity, collision and recovery actions run without Minecraft movement overwriting them. Minecraft follows on both the client and integrated server, then resumes control at the final position. Ordinary scenes retain the Minecraft view; fixed Zelda cameras retain their existing view. Steve's walking footsteps, grounded/airborne state and moving/stationary vine climbing are exposed to native enemy AI, including ReDeads and Skullwalltulas, without switching to Link's walking or climbing animations.

Hookshot, longshot and boomerang now run the original Zelda actors. Native damage colliders, actor pull/retrieval permissions, moving hook targets, switches and special dungeon surfaces use the original engine rules. Hookable damage colliders alone do not pull Steve. Placed Minecraft blocks continue to latch through the existing native dynamic geometry stream.

## Automatic launch


Opening the custom `Game/soh.exe` now starts Prism and launches its SoHCraft Minecraft instance automatically. Prism uses its selected/default Minecraft account. If Prism has no saved account, finish its first-run setup and sign in once yourself; SoHCraft does not read or store account passwords or tokens. Minecraft stays hidden and opens its mirror world when you load a Zelda save. Its default behavior saves and quits after SoH exits. The setup script enables Minecraft control for a new installation; F8 switches back to Zelda control.



Run `tools/configure-prism.ps1` once to create or update the managed Prism instance and write `Game/sohcraft-launch.json`. The script discovers the installed Prism executable, uses its normal data directory, keeps existing instance worlds/settings, and installs the packaged mod. It resolves Windows folder redirection to the physical data path so Fabric does not load duplicate libraries. For portable or custom setups pass `-LauncherPath`, `-DataDirectory`, and `-InstanceId`.



`sohcraft-launch.json` lives beside `soh.exe`. Its fields are `enabled`, `launcher` (Prism executable), `dataDirectory` (Prism root), `instance` (instance folder name), and `profile` (optional Minecraft profile name; empty uses Prism's selected account). Paths may be absolute or relative to the SoH executable. Set `enabled` to false to use manual launching. Startup waits briefly for an already-running bridge and makes only one launch attempt per SoH session, so it will not repeatedly open Prism. Status is shown in game and recorded in `sohcraft-launch.log`.



## Updating from an earlier version



Close both games. Extract the new SoHCraft-Windows.zip over your existing SoHCraft folder (keep its `Game` folder) and double-click **Setup.cmd**. Setup recognizes the older SoHCraft `Game`, backs up every game file it replaces into `Game/update-backups/<date-time>`, installs the new executable, runtime DLLs, `soh.o2r`, extractor `assets` and `OOTServer`, selects OpenGL, and installs `sohcraft-0.3.0.jar` into the Prism instance (older SoHCraft JARs move to the instance's backup folder). Saves, co-op saves, your extracted `oot.o2r`, worlds and settings are kept. Version 0.3.0 uses protocol 38; update the native game and Minecraft mod together, and every co-op player needs 0.3.0. Your original SoH installation stays untouched.

Version 0.2.4 adds **Space to vault** while Minecraft controls Steve. Crouch close to a ledge, face it and press Space (as of 0.2.18). The game uses Link's actual young/adult ledge classification and reach, and checks the path, full standing headroom and supported landing before starting. Steve rises, moves across the lip and settles on top, briefly using his scaled crouching pose. The Minecraft camera follows him in ordinary scenes; fixed OoT cameras retain their original view. Movement returns to Minecraft at the final position. Crouching is required to start a vault and retains the same native child/adult height reach. Link stays hidden throughout the vault, including its teleport handoff. Crouch keeps ordinary edge protection; Space performs a normal Minecraft jump when no eligible vault is found. This covers grounded ledge vaults; airborne ledge catching remains a separate feature.

Version 0.2.3 restores Minecraft's crouch edge protection on placed Minecraft blocks and native OoT floors, including corners. Releasing crouch or jumping retains normal movement. Link's hidden body no longer starts competing native ledge grabs, climbs or automatic edge jumps while Steve controls movement; contextual pushing, crawling and scripted sequences retain their native actions.

Equip the **Deku Stick** through Link's J inventory and select its Minecraft hotbar mirror. Touch its aimed tip to a lit OoT torch, then bring the burning tip to a web or unlit torch. Look toward the flame or down toward a floor web to position the tip. Native fire effects, switches, burn duration and stick consumption are retained. Changing away from the stick or entering water extinguishes it. This uses Link's Deku Sticks; ordinary Minecraft sticks retain their normal Minecraft behavior.

Version 0.2.2 scales Steve to Link's current age automatically. Young Link uses a 44-unit standing height and adult Link uses 68 units, taken from SoH's `Player_GetHeight`. At 40 native units per block, Steve's standing hitbox is 1.1 blocks tall as a child and 1.7 as an adult. Minecraft's actual scale attribute sizes his model, armor, held items, eye height, hitbox and crouching/swimming poses together on the local client and integrated server. First- and third-person cameras follow those eye/body dimensions. Age changes, loading another save and respawning pick up the current age without a manual setting. World blocks retain their existing size. The age modifier is transient, preserves other scale modifiers and is removed when the bridge disconnects.


Version 0.2.0 adds the vanilla Ocarina of Time item catalog to Minecraft. There are 151 registered Zelda item types. The renderer reads the original display lists, vertices and textures from your own local `oot.o2r` and `soh.o2r` archives: 138 entries have original 3D model recipes and 13 use their original item icons. The mod does not ship or download Zelda assets. These are inventory/held/dropped Minecraft items; quest rewards with no standalone model retain their original icon. Equipment does not yet replace Steve's armor with Link's animated clothing, and the Master Sword's original hand-held model includes the native hand geometry.



**J opens/closes Link's actual pause inventory during Minecraft control.** Use **WASD or arrow keys** to select items, **1/2/3** to assign C-left/C-down/C-right, **Q/E** to change pages and **Enter** to equip gear. Controllers retain their normal Zelda inventory bindings. Closing it resumes Minecraft control automatically. Minecraft's own inventory remains on **E** during play.


Minecraft mirrors only Link's equipped **B/C items**, with his equipped shield in the offhand. Each tool uses one slot. Rupees, maps, songs, upgrades, quest rewards, keys and loose ammo stay in the Zelda inventory/save rather than filling Minecraft slots. Acquired items become available through J; equipping them there adds their Minecraft mirror. Changing assignments, bottle contents or saves removes obsolete mirrors. Ordinary Minecraft items keep their slots. A full Minecraft inventory must have a free slot before adding a new mirror; occupied offhand items are moved safely when space permits. Hotbar selection never rewrites Link's button assignments.


Left-click with a Zelda sword, stick or hammer uses Minecraft melee, cooldown, critical hits and applicable weapon effects. Shields use Minecraft's block pose, quarter-second windup, directional protection and disabling rules, with the existing native ricochet collider. Hold/release right-click with the **bow or slingshot** for Minecraft bow charging, velocity, gravity and critical shots. They fire the original OoT arrow/Deku-seed artwork, consume Link's native arrows/seeds and elemental-arrow magic, and hit both Minecraft mobs and Zelda damage targets. Zelda enemies and puzzle colliders receive the appropriate original weapon damage flag, including fire/ice/light arrows. Original sword/shield ownership and native breakage remain authoritative rather than creating a separate equipment economy.

Click **right mouse** once with the **hookshot, longshot or boomerang** to fire toward the crosshair. Holding does not repeat shots; clicks during flight/pull are ignored. After catch, release and click again. The boomerang launches immediately without native aim, throw-animation delay or automatic Z-targeting. It returns and retrieves items through the original native actor. Zelda simulates the real tip/chain, range timers, boomerang arc, collisions, stun, retrieval and return/catch; the longshot retains its original extra reach. Hookshot pulls use native Zelda movement while Steve's camera/body remain active. The native tip/chain are hidden after catch; during flight the rendered chain ends below/right of Steve's camera. Very close tip geometry is omitted in first person while its native collider continues updating. Boomerang outbound flight follows the crosshair with no target homing; native return-to-player remains active. Native scene/item/age restrictions still apply. Held-item slider settings remain cosmetic and do not change projectile reach or aim. Every native target, pickup, dungeon puzzle and multiplayer tool combination has not been replayed.

Spells, bottles, trades, lens/beans and ocarinas retain their native world actions, activated from their equipped Minecraft mirrors. Native sequences take movement control when their original scripts require it. Right-click an ocarina to play with **1â€“5** for the five notes; **G** cancels. Tunics/boots are changed through Link's equipment page and retain Zora breathing, iron-boot sinking and hover-boot support without taking Minecraft inventory slots. See `TESTING.md` for tested scope; temporary fishing contexts, every bottle/trade interaction, song effect and a complete progression run remain unverified.


Version 0.1.13 fixes first-person sword/shield/hand jitter when turning through north at +180/-180 degrees. Minecraft's hand-sway history now stays on the same turn as the current camera angle, including both interpolation samples, instead of interpreting the boundary as a full rotation. Ordinary turn sway remains enabled. Teleports, respawns and native camera/control handoffs reset the old yaw/pitch sway to the new view. Controls and the protocol layout remain the same.



Version 0.1.12 adds native pushing/pulling and crawlspace traversal. Face an eligible Zelda object and press G (or contextual right-click without a Minecraft shield) to grab it. W pushes, S pulls, and G releases. Face the center of a crawlspace entrance and press G, then use W/S to crawl forward/backward; exiting restores normal Minecraft control. Steve follows Zelda's camera and body position and uses a low swimming/crawl pose while inside. Native object strength, switch, movement and randomizer eligibility rules still apply. The Minecraft replacement can enter crawlspaces at either native age. Short movement-key taps are retained until Zelda's next player tick.



Gold Skulltulas now receive Minecraft weapon hits through their native damage colliders and retain Zelda's death/token behavior. They remain solid like other native creatures. Friendly NPCs keep collision without becoming Minecraft attack targets.



Minecraft function keys and F3 shortcuts are forwarded during Minecraft control. F3 toggles the debug screen, F3+F4 opens the game-mode selector (hold F3 and press F4 to cycle, then release F3 to apply), and Shift+F3 opens profiling. These overlays remain visible in fixed Zelda views. F1 toggles the Minecraft HUD, F2 uses Minecraft's screenshot function, and F5 changes Minecraft perspective. F8 and F10 retain bridge controls, F11 controls the visible SoH window, and Escape opens SoH's menu. Minecraft world debug lines such as F3+B hitboxes are not exported into the native renderer, and F2 captures Minecraft's overlay render rather than the combined SoH view.



Version 0.1.11 fixes native shield ricochets, adds Minecraft-style climbing on Zelda ladders and vines, and uses Zelda's fall damage and landing rules. Hold right-click with a Minecraft shield to return native projectiles that Link's metal shield normally reflects, including Deku nuts and Octorok rocks at either age. Native shield bounces no longer wear or break the Minecraft shield; ordinary Minecraft combat retains its own shield durability. While touching a Zelda ladder or vine wall, move into it to climb, use Space to ascend and Shift to hold position, following Minecraft's normal climbing physics. Crawlspaces and ordinary walls are not climbable.



Steve's fall height now reaches native floor actors, so a sufficiently high jump onto the center of the Deku Tree's floor web triggers its normal break sequence. Zelda handles fall damage once, with its normal safe-floor exceptions, zero/half/full-heart thresholds, defense and configured damage modifiers. Minecraft's independent fall damage is suppressed while connected, preventing a high fall from killing Steve when the same fall would only cost Link a heart. Climbing, swimming, flight, teleports and cinematic control reset the tracked fall.



Version 0.1.10 merges Zelda interactions into Minecraft control. Press G for the native action button: open doors/chests, talk and advance item/NPC dialogue. Up/Down select dialogue choices. Right-click also activates an offered native interaction when Steve is not holding a Minecraft shield; holding right-click with a shield retains blocking priority. Native item awards, eligibility checks, locked doors, chest flags and cinematics still run through Zelda. Steve follows the native pose and camera during those sequences, and received Zelda items remain visible above him. Native item animations are not retargeted onto the Minecraft skeleton.



Steve and Link share the same current and maximum heart count. Each Zelda heart (16 native units) corresponds to one Minecraft heart (2 health points). Minecraft damage still reduces Zelda hearts, but Zelda exclusively owns healing (hearts, fairies and native potions). Minecraft food, regeneration, potions and direct health gains cannot heal either player. Hunger and saturation remain full while linked, without starvation or food regeneration. Food item stacks retain their ordinary consumption behavior. Heart pickups synchronize back to Steve, heart containers update Minecraft capacity, and an acknowledged server ledger prevents old snapshots or simultaneous hits/pickups from applying a change twice. Zelda controls death and continuing; the hidden Minecraft player respawns after native health is restored. Minecraft blocking creates a directional native metal-shield collider, using Zelda's bounce/projectile collision rules while preserving Link's saved equipment. Native shield bounces preserve the Minecraft shield's durability as of 0.1.11.



Version 0.1.9 reduces work for Steve, dropped items and other animated Minecraft meshes. Pose updates reuse their existing materials and display lists, compatible opaque triangles share texture setup and vertex loads, and Minecraft reuses its export buffers. Dynamic geometry has eight times finer position precision to reduce snapping and distortion as small item faces rotate or Steve's limbs animate. Lighting, fog and the model's size use the corresponding inverse transform. Fixed Zelda views skip the unused Minecraft HUD readback; opening Minecraft inventory or another screen resumes overlay capture. Actual displayed FPS still depends on both games and your graphics settings.



Version 0.1.8 gives Steve solid collision with Zelda NPCs and enemies that have active native body colliders. Swept movement prevents walking through their bodies, and a moving NPC can push stationary Steve clear without pushing him through terrain. Friendly NPCs remain separate from Minecraft attack targets. Minecraft blocks now also register with SoH's dynamic terrain collision: native actors can stand on them and collide with their walls and undersides. Slabs, stairs, fences and doors use Minecraft's actual collision shapes, and breaking or changing blocks updates the native shapes. Scene transitions clear the previous area's terrain until Minecraft resends its builds.



Version 0.1.7 keeps the skybox, sun and moon centered on the same Minecraft camera used for each display frame. Walking, jumping and third-person camera offsets no longer leave sky geometry following Zelda's slower game ticks. Native sky rotation, scale and deliberate camera offsets are preserved. This adjustment is limited to the active Minecraft camera; fixed Zelda cameras, native controls, menus and cutscenes keep their normal rendering.



Version 0.1.6 keeps Zelda's active fixed, prerendered, pivot and side-scroll cameras. These views always show the Minecraft body, including when Minecraft's selected perspective is first person. Under F8 Zelda controls, the skin follows native Link's feet, facing direction and walking animation without taking over Zelda movement or interactions; Navi and shadow anchors follow the replacement. Fixed views use Zelda's HUD and omit the first-person hands overlay, while Minecraft inventory/screens remain available under Minecraft control. Ordinary areas retain the selected Minecraft first/third-person camera. Link remains visible until a connected Minecraft client supplies the replacement mesh, and native scripted sequences retain their usual behavior.



Version 0.1.5 refreshes Link's native body anchors even while his model is hidden. Navi follows the Minecraft character's head, and the native foot shadow follows its feet rather than Link's last drawn pose. Link's position is applied before the native player update so terrain collision and nearby actors use his current location; the focus point, damage cylinder and body anchors are synchronized again after the update and during display presents. Standing/crouching head height comes from Minecraft. F8 restores normal Zelda controls; version 0.1.6 keeps the Minecraft appearance in fixed views.



Version 0.1.4 applies Ocarina of Time's live ambient, directional and nearby point lights to Minecraft blocks, third-person character models and captured world entities/particles. Day/night, room lighting and scene lighting adjustments tint and dim them while retaining Minecraft's material colors, ambient occlusion and block light. The native fog uses the same scene color and distance calculation as Zelda geometry. Lighting and fog refresh on each display present without requiring a block mesh resend. Texture transparency and particle fading remain separate from the fog factor. The first-person HUD/hands overlay continues to use Minecraft's own rendering.



Version 0.1.3 resends the texture atlas, character textures and loaded block meshes after each native world/collision reset, including loading screens and returning to an earlier area. Dropped and thrown items now use Minecraft's captured item models, and dropped items collide with Zelda's exact terrain on both the client and integrated server. Mesh updates are consumed and drawn on each SoH display frame, so Minecraft character poses and particles can animate above Zelda's 20 Hz simulation rate. Actual smoothness still depends on the selected display FPS and both games' performance.



Changes in 0.1.1 cover native block texture materials, animated sprite updates, menu routing, enemy combat proxies and damage, Minecraft health reporting, and third-person mesh/camera rendering. SoH refreshes the Minecraft camera on each interpolated display frame, and the hidden Minecraft client no longer imposes a 260 FPS limit.



## Versions



| Component | Version |

|---|---|

| Ship of Harkinian | ocarina-coop `6818a6568` (ShipwrightOnline 1.1 + Story Co-op, SoH 9.2.3 development base) with ShipwrightOnline `c4695837` |

| Minecraft Java | 26.3 â€” same version as the referenced SkyCraft checkout |

| Fabric Loader | 0.19.5 |

| Fabric API | 0.161.0+26.3 |

| Java | 25 or compatible newer Java; development tested with Java 26 |

| SkyCraft base | `bfcaf178524b92c2cdeb88e4ce0f13ef9ded6f32` |



## Setup with Prism Launcher



1. For a new installation, extract `SoHCraft-Windows.zip` and double-click `Setup.cmd`; follow `START-HERE.txt`. For command-line setup, run `tools/install.ps1 -SourceGame "C:\path\to\your\SoH 9.2.3"` to create a separate SoH installation. The default destination is `SoHCraft/Game`. It copies your extracted `oot.o2r`, controller mappings, settings and saves, and installs this build's executable, `soh.o2r`, extractor assets and OOTServer. It refuses to overwrite an existing destination.

2. Setup.cmd runs `tools/configure-prism.ps1` for you. With command-line installation, run it yourself. It creates the SoHCraft instance in Prism automatically. You can also manually import `SoHCraft-Prism.zip`; pass that instance folder name with `-InstanceId` when configuring automatic startup. For custom/portable setups, pass `-LauncherPath` and optionally `-DataDirectory`. Minecraft 26.3's Prism metadata selects Java 25.

3. Start the new `Game/soh.exe`. It starts Prism and its Minecraft instance for you. Prism downloads the required Minecraft/loader files and uses your saved account. Sign in once in Prism if it requests an account. Minecraft runs hidden, opens a separate world named `SoHCraft`, and connects automatically.

4. Load an Ocarina of Time save and close the SoH menu. Minecraft control is enabled by the setup script; **F8** toggles between Minecraft and Zelda control. Wait a few seconds for terrain to arrive.



The Fabric JAR alone cannot modify a stock `soh.exe`. Code changes in SoH require the supplied custom executable. Do not put the JAR in SoH's `mods` folder.



## Controls



| Action | Control |

|---|---|

| Switch between Zelda and Minecraft control | F8 |

| Walk / look | WASD / mouse |

| Jump / sneak / sprint | Space / Shift / Ctrl |
| Mount / dismount Epona (when stopped) | G near her side / G while riding |
| Ride / steer / brake / spur Epona | W / A,D / S / Space |

| Inventory / hotbar | E / number keys / wheel |

| Mine placed Minecraft blocks / place or use | Left / right mouse |

| Toggle Minecraft pause menu / close a Minecraft screen | F10 |

| Open SoH menu and suspend Minecraft control | Escape; F1 also works under Zelda control |

| Toggle Minecraft HUD | F1 during Minecraft control |

| Minecraft debug screen / profiler | F3 / Shift+F3 |

| Minecraft game-mode selector | Hold F3, press F4 to cycle, release F3 to apply (requires game-mode permission) |

| Minecraft screenshot (overlay render only) | F2 |

| Visible SoH fullscreen | F11 |

| Cycle first person / third person behind / third person front | F5 |

| Rebind SoHCraft keys | Options > Controls > Key Binds > SoHCraft |

| Zelda interactions / advance native dialogue | G; native text also accepts Enter, Space and left/right-click, including while holding a shield |

| Grab/release Zelda push objects | G; contextual right-click can also grab |

| Push / pull a grabbed object | W / S |

| Enter Zelda crawlspaces / move through them | Face entrance, G; W / S to move |

| Native dialogue choices | W / S or Up / Down, then G, Enter or Space |

| Block / ricochet native projectiles with a Minecraft shield | Hold right mouse |

| Climb Zelda ladders/vines | Move into the surface / Space; Shift to hold position |

| Link's actual inventory / resume Minecraft control | J |
| Native inventory select / C-button assignment / pages / equip gear | WASD or arrows / 1, 2, 3 / Q, E / Enter |
| Bow / slingshot charge and fire | Hold/release right mouse |
| Hookshot / longshot fire | Click right mouse once; release before the next click |
| Boomerang throw | Click right mouse once |
| Other equipped Zelda item abilities | Right mouse |
| Zelda swords / Deku stick / hammer | Left mouse |

| Ocarina notes / cancel | 1â€“5 / G |

| Other Zelda puzzle controls / fallback | F8 and normal SoH controls |



Minecraft starts in survival with an empty inventory. The world allows local commands. Escape always goes to SoH; use E to toggle inventory or F10 to close a Minecraft screen.



To raise display FPS, set **SoH Settings â†’ Graphics â†’ Current FPS** to the desired value. Turn off **Match Refresh Rate** and **Enable Vsync** if you want to exceed your display refresh rate. The bridge follows SoH's setting; actual FPS depends on both games' workload. Zelda simulation and Minecraft physics retain their normal tick rates.



## Implemented



- Windows shared memory with heartbeat checks, input forwarding, and teleport acknowledgement.

- SoH scene, save slot, age, and Master Quest separation: builds in one slot do not overlap another slot's world coordinates.

- Native static and moving-object collision triangles sent to Minecraft's smooth collision system, plus water surface data.

- Minecraft movement applied to Link and a Minecraft first-person camera applied to the native SoH view.

- Minecraft HUD, hands, inventory, and screens drawn over the SoH viewport.

- Placed Minecraft block meshes and atlas textures translated into SoH display lists, using its normal world depth testing.

- Native scene fog and live ambient, sunlight/moonlight and nearby Zelda point lights affect Minecraft world meshes, including the third-person character. Minecraft tint, ambient occlusion and emissive/block light are retained.

- Minecraft world storage retains placed blocks across launches; Zelda saves remain in the separate game folder.

- Control release on disconnect, loss of focus, native menus, transitions, and cutscenes.

- Hittable Zelda enemy colliders mirrored to Minecraft; weapon attacks use Zelda damage types, reactions, and immunity checks.

- Active Zelda NPC/enemy body colliders stop Steve and moving native bodies push him clear. Actors with disabled or intentionally passable native body collision retain their native behavior.

- Placed Minecraft block collision shapes become native Zelda floors, walls and ceilings for actors using normal terrain collision; removal and shape changes update that terrain.

- Bidirectional shared current/max hearts, native healing and native/Minecraft damage, heart-container capacity, acknowledged concurrent changes and native-driven death/respawn.

- Native contextual interactions under Minecraft control, dialogue advancement/choices, native item awards and visible get-item models, with Steve following cinematic poses.

- Native object grabbing and pushing/pulling, crawlspace entry/traversal and a low Minecraft crawl pose.

- Gold Skulltula weapon-hit targets alongside protected friendly NPCs.

- Minecraft function-key forwarding, F3 debug/profiler overlays and the F3+F4 game-mode selector, including fixed Zelda views.

- Minecraft shields use the native directional metal-shield collider and projectile reflection at either age, preserving Link's saved equipment and Minecraft shield durability for native bounces.

- Zelda ladders and vines use Minecraft climbing physics, including ascending and sneaking to hold position.

- Zelda owns fall damage and floor-specific landing behavior; Steve's high landing can break the Deku Tree floor web.

- First- and third-person cameras, captured Minecraft avatar skins/armor/items, and captured entity/particle meshes drawn by SoH.

- Zelda's fixed/prerendered/pivot/side-scroll cameras retain their framing and show the Minecraft character under both Minecraft and Zelda controls.

- Dropped and thrown item models, including their textures, bobbing and spinning; dropped items land and remain on Zelda's terrain, and wait for collision to reload during area transitions.



## Current limitations



- Item models and inventory sync are implemented; the full set of native abilities has not been validated through every puzzle, enemy and item context. Zelda projectile effects on ordinary Minecraft mobs are pending.

- Combat is experimental. Native boss weak points and special weapon requirements still apply. Complex bosses, fairy/continue variants and complete progression require gameplay validation. Switching with F8 leaves normal Zelda controls available.

- Original Zelda terrain mining is optional and OFF by default; enable or reset it through Mod Menu. Placed Minecraft blocks remain independently mineable.

- The separate lightweight export path for arrows, shadows, block cracks and block-selection outlines is not implemented yet. Dropped and thrown items use the captured model path instead.

- Experimental online co-op (ShipwrightOnline, Story Co-op or MMO) runs through the e4mc Minecraft connection with separate co-op saves. A session between two PCs, every dungeon/boss and randomizer seeds have not been played through yet. See the online co-op section and TESTING.md.

- This compiled build only includes OpenGL; its DirectX 11 backend crashes with the LLVM-MinGW toolchain, so it is left out and any saved backend falls back to OpenGL.

- Transparent triangles use native blending; complex transparency ordering remains approximate. Sprites larger than 32Ã—32 are resampled for the native texture budget. Resource packs, shaders, mirrored-world enhancements, and other game mods have not been validated.

- Native moving platforms and scripted interactions may need F8 Zelda control. This is not ready for a complete progression run.

- Placed-block terrain uses a bounded native mesh budget (4,096 vertices / 8,192 triangles), merging compatible shapes and preferring nearby boxes when a build exceeds it. Scripted movement that bypasses Zelda terrain collision can still pass through blocks; this does not add new enemy pathfinding or block-breaking AI.



## Troubleshooting



- **Waiting for Minecraft:** confirm that the Prism instance is running and both programs run under the same Windows user. Only one SoHCraft host can own the shared-memory mapping.

- **F8 does not switch:** load a save, focus SoH, and close native menus/cutscenes. The bridge waits for Minecraft's terrain and teleport acknowledgement before taking over.

- **Want to see the Minecraft window:** replace `-Dsohcraft.startHidden=true` with `-Dsohcraft.showWindow=true` in this Prism instance's Java arguments. The mod still suppresses Minecraft's world drawing while connected.

- **Restart SoH during development:** add `-Dsohcraft.quitWithSoH=false`. The provided Prism configuration otherwise saves and closes Minecraft when its SoH process exits.

- Logs: the separate SoH folder's `logs/`, and the Prism instance's `minecraft/logs/latest.log`.



## Build from source



For Fabric, use Java 25+ and run `fabric/gradlew.bat build`; the mod is generated in `fabric/build/libs/`. The Gradle wrapper downloads its own build dependencies.



The game side lives in the `sohcraft` branch of [Shqn3/ocarina-coop](https://github.com/Shqn3/ocarina-coop/tree/sohcraft), a GitHub fork of [cranebeaker/ocarina-coop](https://github.com/cranebeaker/ocarina-coop), which is in turn a fork of [ShipwrightOnline](https://github.com/lukegrahamSydney/ShipwrightOnline). The branch holds the SoHCraft adapter, the time-of-day, elevator and footstep changes, the ShipwrightOnline private-dungeons fix, LLVM-MinGW portability fixes, and OOTServer's `--loopback`/`--stop-on-stdin-eof` options. That code stays in the fork, under its authors' terms; this repository holds only SoHCraft's own files.

```powershell
git clone --branch sohcraft https://github.com/Shqn3/ocarina-coop.git SoHCraftOnline
git -C SoHCraftOnline submodule update --init --recursive
python tools/prepare_mingw.py SoHCraftOnline
```

`tools/prepare_mingw.py` applies the remaining submodule portability fixes (libultraship, ZAPD, OTRExporter) for LLVM-MinGW, including leaving out the DirectX 11 backend. The included binary uses LLVM-MinGW 20260922, CMake 3.31.10, Ninja and prebuilt `x64-mingw-static` vcpkg dependencies. Configure with `SOHCRAFT_PREINSTALLED_VCPKG=ON`, `USE_AUTO_VCPKG=OFF`, the vcpkg toolchain, matching `VCPKG_TARGET_TRIPLET` / `VCPKG_HOST_TRIPLET`, and `BUILD_REMOTE_CONTROL=OFF`; build the `soh` and `GenerateSohOtr` targets. Build OOTServer from `server/` with the same compiler. The native adapter sources are also copied to `soh/soh/Enhancements/SoHCraft` for reading.

ocarina-coop's two-client test harness runs against this build: `python tools/coop-test/run.py --build-dir <x64/Release> --server <OOTServer.exe> --work <scratch> --o2r <your oot.o2r>` (OpenGL by default).

Native transport tests are in `tests/native_tests.cpp` and the co-op bridge layout tests in `tests/native_coop_tests.cpp`. Compile with C++20, include the adapter directory, compile `Link.cpp`, and link `advapi32`. They run without a ROM or Minecraft. Fabric's inherited triangle and ray collision tests run during its build.



## Support

SoHCraft is free. If you'd like to support its development, donations are welcome at [ko-fi.com/shqne](https://ko-fi.com/shqne).

## Credits and licensing



- [SkyCraft by chasmlol](https://github.com/chasmlol/SkyCraft): the Fabric implementation and native transport/protocol derive from its MIT-licensed source. Its original copyright notice is retained in `LICENSE-SkyCraft.txt` and `fabric/LICENSE`.

- [Shipwright / Harbour Masters](https://github.com/HarbourMasters/Shipwright): the native game and hooks. Component notices are in `licenses/`.

- [ShipwrightOnline by lukegrahamSydney](https://github.com/lukegrahamSydney/ShipwrightOnline): the online netcode, OOTServer, actor/enemy/boss synchronization and parties.

- [ocarina-coop by cranebeaker](https://github.com/cranebeaker/ocarina-coop): Story Co-op (shared progress, team save, cutscenes and time travel together). Neither project published a license file at the time of this release; see `licenses/ShipwrightOnline-ocarina-coop.txt`

- [Fabric API](https://github.com/FabricMC/fabric): distributed with its original bundled license.

- [Prism import documentation](https://prismlauncher.org/wiki/help-pages/zip-import/).



No ROM, extracted Nintendo assets, Minecraft game JAR, personal save, or account credentials are included in the distributable ZIPs. `tools/install.ps1` copies extracted Zelda assets only from your own installation.

