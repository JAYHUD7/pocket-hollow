# Pocket-Hollow v1.7.3 — Open Source Files

Contains the Android launcher sources (`android/`) and all 74 modified native C/C++/header port files (`native/`), plus the native `CMakeLists.txt`.

All in-game options live in the Extra Options menu (the PDA): press `L3 + R3` together, then use `L` / `R` to switch tabs. Settings are saved automatically.

## About 120 FPS
A 120 FPS build was developed and tested, but it isn't really playable on phones yet: keeping it from overheating took underclocking the device and an active cooling fan, and it still ran hot. Since most phones are passively cooled and can't be underclocked, 120 FPS has been shelved and that work went into the 60 FPS build instead.

## What's New in v1.7.3

### Fixes
- **Disappearing targets with a wider FOV:** with Field of View raised above Default, small far-away objects could vanish. One example is the red target you shoot to open a gate in Ocean Force Point Temple. The game hides objects once they get too small on screen, and a wider FOV makes everything smaller. Objects now appear and disappear at the same distances as at the default FOV, while you keep the wider view.
- **Krystal in the Krazoa Palace cutscene:** in the scene where Fox catches Krystal at the edge of the pit, she hung too low and was out of the shot when Fox reaches down to help her up. Playable Krystal's model was using the same model number as the cutscene Krystal, so the cutscene loaded the wrong model and animations for her. Playable Krystal now has her own number, and the cutscene plays like the original again.

## v1.7.2

#### HD HUD and UI by CYB3RTR0N
- The bundled HD Textures now use **CYB3RTR0N's HD HUD and UI** (health, magic bar, C-menu, icons, maps and more) on top of Marcelus's HD world textures. Huge thanks to CYB3RTR0N.
- The launcher now notices when the bundled HD pack has changed and unpacks it again, so updating from an older version actually gives you the new HUD.

#### Extra Options Menu
- **Six tabs:** Camera, Character, Controls, Cheats, Mods and Trophies. The Gameplay tab has been removed.
- **Cheats tab reorganized** so similar cheats sit together: health and invincibility, then items, then movement, then the puzzle and challenge helpers.
- **New cheat: Max Fuel Cells**, which keeps your fuel cells topped up to 15, enough for any Arwing trip on the world map. Fuel cells out in the world are left alone, so you can still collect them.
- **Climb Speed** moved from Gameplay into the Cheats tab.
- **Removed:** Skip Cutscenes and Instant Dialogue Text.

#### Launcher
- The launcher is now translated into **French, German, Italian and Spanish**.

#### Fixes
- **Hold-A Auto-Mash:** works again for rock lifting and both strength tests (LightFoot Village and the Krazoa test). Holding `A` counts as 30 presses a second, starting the moment you press it. Walk up to a rock and hold `A`: Fox puts the staff under it and lifts it in one go.
- **Vulkan switching to OpenGL ES by itself:** the launcher's crash check could flip the renderer to OpenGL ES after a single launch that didn't finish, or because of another Pocket-Hollow build on the same phone. It now only switches after two failed starts in a row, keeps its marker in the app's private storage, and tells you on screen if it ever switches.
- **Fox's stretched polygons:** Fox would sometimes have stretched lines shooting off his model for a moment while jumping. Broken bone positions are now caught and repaired for Fox the same way they already were for Krystal.
- **Less background work:** a leftover debug log that wrote up to 40 lines a second while playing as Krystal is switched off.

## v1.7.1
- **Moon Jump controls:** a new Hold LB option, plus an on-screen **MOON** button when touch controls are showing.
- **Fixes:** ledge auto-jumps at 2x Speed Boost; Krystal's staff lining up in switches and keyholes; Krystal's boost staff standing straight; Moon Jump skipping map loads (it now switches off near loading spots).

## Extra Options Reference (v1.7.3)

### Camera
- **Field of View:** Closest / Closer / Default / +10° / +15° / +20° / +25°. The closer settings zoom the lens, so the camera never fights the game's own camera logic.
- **Camera Y-Axis / X-Axis:** Normal or Inverted.

### Character
- **Playable Character:** switch between Fox and Krystal at any time, saved across restarts.
- **Full Cutscene Fur:** Off (Vanilla) or On (Always Full).
- **Krystal in Talking Cutscenes:** when playing as Krystal, voiced cutscenes switch to Fox so his voice and face match, then switch straight back. Can be set to Keep Krystal.

### Controls
- **R3 360° Cam Toggle:** double-click `R3` to toggle the 360° free camera.
- **Free Cam Recenter:** choose the recenter button.
- **Staff Aim Y-Axis / Arwing Y-Axis:** Normal or Inverted.
- **Bottom-Left Radar:** Show or Hidden.

### Cheats
- **Infinite Health:** health refills to full every frame. A single hit bigger than your whole health bar (for example on Hard Mode 3x) can still knock you out.
- **Arwing Invincibility:** keeps the Arwing's health full and its bombs topped up.
- **Infinite Magic:** magic stays full.
- **Max Resources:** keeps Scarabs, Bomb Spores, Moon Seeds, Fireflies (once you own the Lantern) and Tricky's food topped up.
- **Max Fuel Cells:** keeps fuel cells at 15 for world-map trips.
- **Never Feed Tricky:** Tricky's energy never runs out.
- **Speed Boost:** 1.25x / 1.5x / 2x running speed on foot.
- **Moon Jump:** hold Z, D-Pad Up, Y or LB (or the on-screen MOON button) to float upward.
- **Climb Speed:** Normal / 2x / 4x for ladders and climbable rock walls, with the animation sped up to match.
- **Perfect Fear Test:** the needle in the Krazoa Test of Fear stays centred in the green; the test still completes and awards the spirit normally.
- **Easy Flame Challenge:** LightFoot Village's timing challenge keeps its first-round green zone every round and the line moves slower.
- **Easy OFP Electric Floor:** the safe path across the electrified floor runs in a straight line.

Any cheat pauses achievement tracking. The Trophies tab shows a red "TRACKING PAUSED" line whenever a cheat is on.

### Mods
- **Hard Mode:** enemies deal 2x or 3x damage.
- **One-Hit Kills:** regular enemies go down in one staff hit (bosses keep their phases).
- **Enemy Respawn Delay:** Normal / 2x Longer / 4x Longer / Never for enemies that respawn on a timer.
- **Easier Overhead Hits:** gives staff swings extra upward reach so flying enemies hovering just above you can be hit.
- **Unlock All Abilities:** grants every staff spell, the Firefly Lantern, all Scarab bags, all 12 area maps, 7 hearts, full magic and Tricky's commands. Story items (keys, the Golden Root, Rock Candy, spellstones, spirits) are never touched. Requires holding `A` to confirm. While it's on it applies to whichever save you load, and turning it off doesn't remove what it gave, so switch it off before loading a save you want to keep untouched.

### Trophies
- **34 achievements:** staff spells, every Krazoa Spirit and Spellstone, the main bosses, collectibles, enemy kill counts, Tricky feeding, completion percentage and more. A banner pops up when one unlocks, and progress already in your save unlocks automatically.

### Launcher Toggle: Hold-A Auto-Mash
- Turned on in the launcher, not the PDA. Holding `A` auto-mashes at 30 presses a second for rock lifting and the strength tests.

## Previous Releases

### v1.7.0
- New Extra Options tabs, the Cheats, Mods and Trophies systems, and Krystal in Talking Cutscenes.
- Fixes: the night sky turning flat green, Krystal's climbing position and camera, Krystal's staff grip, warp "seeing double" copies showing Fox, a save-load crash, and camera zoom stutter while falling.
- Performance: about 40% less CPU on the main game thread through precise sleep-based frame pacing and batched object matrices.

### v1.6.0
- **Playable Krystal swap (live, mid-game)** with Krystal's real textures, 36-joint animations, voice clips, full staff and melee hitboxes, and back-holstered staff alignment.
- **360-degree free camera** toggled with a quick double-click of `R3`.
- **World lighting stability fix** for intermittent lighting glitches.
- **Thermal and performance optimizations:** busy-spin CPU waits replaced with vsync/sleep pacing so devices run cooler.
