# Pocket-Hollow v1.7.0 — Open Source Files

Contains the Android launcher sources (`android/`) and all 66 modified native C/C++/header port files (`native/`), plus the native `CMakeLists.txt`.

All new options live in the in-game Extra Options menu: press `L3 + R3` together, then use `L` / `R` to switch tabs. Settings are saved automatically.

## About 120 FPS
A 120 FPS build was developed and tested, but it isn't really playable on phones yet: keeping it from overheating took underclocking the device and an active cooling fan, and it still ran hot. Since most phones are passively cooled and can't be underclocked, 120 FPS has been shelved and that work went into the 60 FPS build instead, with everything below added to the main release.

## What's New in v1.7.0

### New Extra Options Tabs
The Extra Options menu now has seven scrollable tabs: **Camera, Character, Controls, Cheats, Gameplay, Mods and Trophies**.

### Cheats
- **Infinite Health** — health refills to full every frame (a single hit bigger than your whole health bar, e.g. on Hard Mode 3x, can still knock you out).
- **Infinite Magic** — magic stays full.
- **Max Resources** — keeps Scarabs (up to your bag's limit), Bomb Spores, Moon Seeds, Fireflies (once you own the Lantern) and Tricky's food topped up. Fuel cells and the Queen EarthWalker's white mushrooms are never touched.
- **Never Feed Tricky** — Tricky's energy never runs out.
- **Speed Boost** — 1.25x / 1.5x / 2x running speed on foot.
- **Moon Jump** — hold Z, D-Pad Up or Y to float upward.
- **Perfect Fear Test** — the needle in the Krazoa Test of Fear stays centred in the green; the test still completes and awards the spirit normally.
- **Easy Flame Challenge** — LightFoot Village's timing challenge keeps its first-round green zone every round and the line moves slower.

### Gameplay
- **Instant Dialogue Text** — dialogue appears in full immediately.
- **Skip Cutscenes (Start)** — press Start to jump to the end of a cutscene; the story progress, items and position changes from the scene are still applied. Save before skipping a cutscene you've never seen, just in case.
- **Climb Speed** — Normal / 2x / 4x for ladders and climbable rock walls, with the animation sped up to match.

### Mods
- **Hard Mode** — enemies deal 2x or 3x damage.
- **One-Hit Kills** — regular enemies go down in one staff hit (bosses keep their phases).
- **Unlock All Abilities** — grants every staff spell, the Firefly Lantern, all Scarab bags, all 12 area maps, 7 hearts, full magic and Tricky's commands. Story items (keys, the Golden Root, Rock Candy, spellstones, spirits) are never touched. Requires holding `A` to confirm. While it's on it applies to whichever save you load, and turning it off doesn't remove what it gave, so switch it off before loading a save you want to keep untouched.
- **Enemy Respawn Delay** — Normal / 2x / 4x / Never for enemies that respawn on a timer.
- **Easier Overhead Hits** — gives staff swings extra upward reach so flying enemies hovering just above you can be hit.

### Character
- **Krystal in Talking Cutscenes** — when playing as Krystal, voiced cutscenes automatically switch to Fox so his voice and face match, then switch straight back to Krystal when the scene ends. Silent moments like chests and levers stay Krystal. Can be set to Keep Krystal.

### Camera
- **Field of View** now goes closer as well as wider: **Closest / Closer / Default / +10° / +15° / +20° / +25°**. The closer settings zoom the lens, so the camera never fights the game's own camera logic.

### Trophies (Achievements)
- **34 achievements** — staff spells, every Krazoa Spirit and Spellstone, the main bosses, collectibles, enemy kill counts, Tricky feeding, completion percentage and more.
- A banner pops up when one unlocks, and the Trophies tab lists them all.
- Achievements are stored per device, and progress already in your save unlocks automatically.
- **Any cheat pauses achievement tracking.** The Trophies tab shows a red "TRACKING PAUSED" line whenever a cheat is on.

### Fixes
- **Night Sky** — fixed the sky turning flat green at night (seen in ThornTail Hollow and Volcano Force Point). The sky now follows the time of day correctly.
- **Krystal Climbing** — fixed Krystal's position and camera while climbing rock walls.
- **Krystal Staff Grip** — improved how Krystal holds the staff while running, in her combat stance and during attacks.
- **Warp Effect** — the "seeing double" copies during warps now show Krystal instead of Fox.
- **Save Load Crash** — fixed a crash that could happen when loading some saves.
- **Camera Zoom Stutter** — fixed the camera jerking back and forth while falling with the closer camera settings.

### Performance
- **About 40% less CPU** on the main game thread with identical smoothness: frame pacing now sleeps precisely instead of busy-waiting, and object matrices are sent to the renderer in single batches.
- Lower CPU use in the renderer's frame pacing as well, so phones run cooler and use less battery.

## Previous Release — v1.6.0
- **Playable Krystal Swap (Live Mid-Game):** Switch between Fox and Krystal anytime in Extra Options (`L3 + R3` -> Character -> Playable Character), saved automatically across restarts. Includes Krystal's real textures, 36-joint animations, Krystal voice clips, full staff/melee combo hitboxes, and flush back-holstered staff alignment.
- **360-Degree Free Camera Improvements:** Free camera now starts OFF by default and toggles via a quick double-click of `R3` (preserving single-click `R3` camera behavior and `L3 + R3` Extra Options).
- **World Lighting Stability Fix:** Fixed intermittent world/environment lighting glitches across scenes.
- **Zero-Delay Hold-A Auto-Mash:** Holding `A` once now immediately auto-mashes for both lifting heavy rocks and the Test of Strength without releasing or waiting.
- **Thermal & Performance Optimizations:** Replaced busy-spin CPU waits with clean vsync/sleep pacing so devices run cooler.
