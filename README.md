# Pocket-Hollow v2.1.3 — Open Source Files

Contains the Android launcher sources (`android/`) and all 367 modified native C/C++/header port files (`native/`), plus the native `CMakeLists.txt`.

All in-game options live in the PDA menu: press `L3 + R3` together (or the gear button), then use `L` / `R` to switch tabs. Move with the D-Pad or stick, press `A` to change a setting and `B` to go back. Settings are saved automatically and most apply instantly.

## About 90 and 120 FPS
90 and 120 FPS are now options in the GRAPHICS tab (60 is the default). They need more power and make the device hotter, and slower devices may not hold them. The earlier 120 FPS build was shelved for those reasons; this version makes it a choice.

## What's New in v2.1.3

**Not run on an Android device yet.** The same fixes are in the PC version (Thornhollow 1.3.1). Only 90 and 120 FPS are affected; 60 is unchanged.

- **Game running a little too fast** (`native/pi_videoinit.c`): with uneven frame times, rounding to the target frame time added up. The extra time is now given back as half a frame.
- **Screen shake ending early** (`native/camera.c`): a sample could land on the wave's zero crossing and end the shake. It now ends when the wave has died down.
- **Tails twitching** (`native/model.c`, `fhChainFollowOrigin`): tail joints missed most of the moves of the world's origin between map blocks.
- **Test of Observation** (`native/ECSH_Shrine.c`): the urn shuffle now steps once per tick, so the pauses have their original length.

## v2.1.2

**Not run on an Android device yet, only simulated.** It is only active in voiced cutscenes, below about 45 FPS, with the 60 FPS setting.

- **Voices ahead of the animation on slow devices** (`native/pi_videoinit.c`, `fhVoiceCatchUp`): `fhAIVoiceClock` in `native/ai_shim.c` reports how much of the voice has really played. When the picture falls behind it, each frame gets up to one extra tick until they match again.

## v2.1.1

**Confirmed on PC, not run on an Android device yet.** Only 90 and 120 FPS are affected; 60 is unchanged.

- **Shots counting more than once** (`native/object.c`): above 60 FPS a shot heard of its own hit a tick late, so it was recorded again before it switched itself off. `fhHitDropRepeat` drops the second report.
- **Dead shots that kept hitting** (`native/SB_CloudBal.c`, `native/667.c`): touching scenery could end a shot before its hit was handled, leaving it active inside the target. `fhHitPending` makes it wait.
- **One shot, one hit** (`fhShotRepeat` in `native/object.c`): used by the galleon's guns, head and propellers (`native/SB_ShipGun.c`, `native/SB_ShipHead.c`, `native/SB_Propelle.c`).

## v2.1.0

**Not run on an Android device yet.** The shared game code was played from start to finish at 240 FPS on PC.

- **Frame-rate independent game code.** The logic clock is 60 ticks a second. `native/frame_timing.h` explains the rules and has the macros (`FH_TICK`, `FH_FRAME_SCALE`, `FH_ISTEP`, `FH_DAMP`, ...). At 60 each one reduces to the original expression. `native/pi_videoinit.c` works out the step for each frame, and hits are handed over once per tick in `native/object.c`. This is why so many object files are new here.
- **Frame Rate setting** (`FoxhollowActivity.java`, `applyFrameRate`): picks the display mode and calls JNI `nativeSetFrameRate` in `native/main.c`, applied on the game thread. Starting at 90 or 120 also allows the prime CPU cores.
- **AUDIO tab** (`buildAudioRows`, JNI `nativeSetVolumes`, `fhAudioSetUserVolumes` in `native/ai_shim.c`).
- **Heat Waves** (config slot 40) and **Arwing Field of View** (slot 41).
- **Arwing** (`native/ARWArwing.c`, `arwarwing_letThrough`): if a solid object holds it for 25 ticks with no headway, it passes through.
- **Scene fades** (`native/2.c`, `native/22.c`): the scene shared by the warp pads fades in 20 ticks instead of 95.
- **Tricky not returning** (`native/Hcurves.c`): `getPatchGroup` left its index unset for points outside a patch's height, so the wrong floor could match.
- **Save data overrun** (`native/23.c`, `saveGame_unsaveObjectPos`): it wrote far past the end of the save data.
- **Missing inventory icons** (`native/texture.c`, `fhLoadMissingMenuIcon`): read from an area that has them.
- **Arwing boarding music** (`native/audio_stream.c`, `AudioStream_StopCurrentVoice`): closing a menu no longer stops a cutscene's stream.

## v2.0.9

- **Screen filters for normal play, 20 of them, any two mixed.** They live in `fh_filter()` in the present shader (`native/gpu.cpp`); ids are saved in settings, so new ones are only added at the end. Each slot is `id * 32 + strength / 5` and both travel in `uniforms.pad.y` (10 bits each). The strength mixes the filtered colour over the plain one; CRT mixes over its curved picture and Pixel uses it for block size.
- **One pass when possible, two when needed.** Colour looks work on the colour they are handed, so they stack in the same pass. Filters that read neighbouring pixels (Remaster, Glow, Toon, Sketch, CRT, Pixel, VHS, Clarity) must read Filter 1's finished picture when they are Filter 2: `fh_filter_prepass()` (`native/gpu.cpp`, called from `native/aurora.cpp` before the swapchain pass) draws the frame with Filter 1 into a screen-sized texture, and `resample_present_into()` then draws that through Filter 2 with a second uniform buffer. No filter, one filter, or a colour look as Filter 2 costs no extra pass.
- **FILTERS tab** in the PDA menu (`FoxhollowActivity.java`, `buildFilterRows`): two filters, two strengths (5% steps), each list leaving out the other slot's filter. JNI in `native/main.c`: `nativeSetScreenFilter`, `nativeSetFilterStrength`, `nativeSetFilter2`. The tab keeps its index at the end and only its place on the strip moves (`tabOrder`), because the other tabs are tied to their indexes.
- Photo Mode (`PhotoMode.java`, `native/camera.c`): starts on the player's Filter 1, skips the filter Filter 2 holds, and hands back to the player's filters on exit.

## v2.0.8

- **Photo Mode.** Opened from the PDA menu (Y, or the PHOTO MODE button). `native/camera.c` (`fhPhotoFrame`, at the end of the file) holds the game with its own time stop, moves the view freely within 700 units of where it started and restores it on exit; it only starts from normal play (no time stop, cutscene or pause menu active). `native/gameloop_main.c` calls it first thing in `gameUpdate`, passes `0xff` to `Obj_UpdateAllObjects` while it is on and skips the HUD, minimap and game-text draws. `native/pad.c` hands the game an idle controller while it is on.
- **Photo looks** are a `fh_photo()` function in the present shader (`native/gpu.cpp`), picked by `uniforms.pad.y` and set through `aurora_fh_set_photo_filter`. With no look chosen it costs one compare.
- `android/java/.../PhotoMode.java` is the screen, the controller and touch input, and the saving: `PixelCopy` of the game's own SurfaceView (so no controls or overlays are in the picture), written as PNG to `Pictures/Pocket-Hollow` through MediaStore. `FoxhollowActivity.java` routes input to it first and adds the menu button.
- The launcher's Better Aiming Mod row moved up with the other mod switches and uses the same switch (`LauncherActivity.java`).

## v2.0.7

- **Better Aiming mod by derNeonLeon (CC0) built in, with all 19 options.** Off by default: turn it on in the launcher MODS tab, then set it up in the new in-game **AIMING** tab (`android/java`). Source and build script are in `native/better_aiming/`, based on v1.2.0 of https://github.com/derNeonLeon/foxhollow-better-aiming with two changes for this port: gyro aiming and the Staff Aim Y-Axis setting add to the mod instead of being overridden, and aim-while-moving reads the real C-stick. `native/better_aiming/build_android.sh` packs it into `android/assets/bundled_better_aiming.zip`.
- The 13 functions the mod hooks are marked `__attribute__((noinline))` (`native/pad.c`, `player.c`, `68.c`, `82.c`, `0.c`, `49.c`, `ARWArwing.c`, `SB_Cloudrun.c`, `iceblast.c`): thin LTO had inlined some of them, so hooks missed calls.

## v2.0.6

- **Vulkan works on Adreno 840 (Snapdragon 8 Elite Gen 5), tested on a real Galaxy S26.** Two changes, both for `Adreno (TM) 84x` on Vulkan only. `native/gpu.cpp` and `native/shader.cpp`: the system driver fails to compile any shader that writes `clip_distances`, so GX clipping is done with a `discard` in the fragment shader instead. `native/gpu.cpp`: Dawn's `vulkan_use_buffer_robust_access_2` is turned off so bounds checks stay in the shader, otherwise the v2.0.5 text bug returns on Vulkan.
- OpenGL ES remains the default on these phones.

## v2.0.5

- **Garbled text on Adreno 840 fixed (Galaxy S26 Ultra and other Snapdragon 8 Elite Gen 5 phones), confirmed on a real S26 Ultra.** `native/gpu.cpp`: Dawn's `disable_robustness` toggle miscompiled the text and HUD vertex reads on this GPU. It's now dropped for `Adreno (TM) 84x` only.
- The Donate button was removed from the launcher.

## v2.0.4

- **Rebindable 360° camera toggle.** `android/.../FoxhollowActivity.java`: the toggle was hardcoded to an R3 double-tap. The CONTROLS tab now has a press-any-button bind (`showKeyCapture`, pref `cam360_key`). Only free buttons are accepted (`keyInUse` refuses A/B/X/Y, L1/R1/L2/R2, Start, the D-Pad, Back and every key in the custom button remap), so it can't take over another control. L3/R3 keep the double tap so the L3+R3 PDA combo still works. `LauncherActivity.java`'s button remap (`promptBind`) refuses keys bound to the camera buttons.
- **Item C-Menu in 360° camera mode.** A bindable C-Menu Button (pref `cmenu_key`, default L3, fired on release) calls JNI `nativeCMenuButton`. In `native/pad.c` a fresh request (under 400 ms) nudges the C-stick so the menu opens. While the menu is open (`cMenuOpen` / `gCMenuOpenAnim`), the real C-stick is passed through to the menu, and `native/66.c` stops the free camera from turning. `native/0.c` clears the request when the menu opens and closes the menu on a second press. This replaces the old `fhIsCMenuBtnHeld`, which read the R3-toggle setting by mistake and kept scrolling the menu while held.
- **360° Cam Sensitivity.** New CAMERA tab setting (config slot 39). `fhConfigCam360SensPct()` in `native/foxhollow_config.c` scales the free camera's yaw and pitch speed in `native/66.c` (Default, 0.5x to 3x).
- **Custom texture packs.** The launcher MODS tab imports a Dolphin pack from a `.zip`. Only `tex1_*.png/.dds` files are extracted, flattened (so no path can escape the folder), into `mods/zz.custom-textures`, which sorts after the HD pack and wins where both replace the same texture. `native/foxhollow_mods.cpp` keeps that group switchable like the HD pack (`fhModsSetCustomTextures`, JNI `nativeSetCustomTextures` in `native/main.c`, launch env `FOXHOLLOW_CUSTOM_TEXTURES`). There are on/off switches in the launcher and the in-game GRAPHICS tab, and a Remove button.

## v2.0.3

- **Sewer gates softlock fixed.** `native/251.c` (pressure plates): a plate rising back up only released its game bit when it overshot its rest height (`>`). At a fixed 60 FPS the 0.125-per-frame rise lands exactly on that height, so the plate stopped there with the bit stuck on. In the sewer between ThornTail Hollow and SnowHorn Wastes this left both portcullis gates "open", and each open gate blocks the top of the other, trapping the player. The release check is now `>=`. Saves with a stuck plate recover on load.
- **USB-C clip-on controllers (Razer Kishi etc.) work in-game.** `native/window.cpp`: on Android, SDL's HIDAPI joystick driver is turned off (it claimed XInput USB pads but needed a USB permission that never shows in-game, so the pad went dead). Android's own input stack now handles every pad. HIDAPI stays on for the GameCube adapter only.
- **Possible fix for garbled text on the Galaxy S26 Ultra (Adreno 840), untested on that phone.** `native/encoding.cpp`: when a texture upload needed row padding (bytesPerRow not a multiple of 256, which in practice means the game's font pages), it's now copied one block row at a time, so a driver that ignores the buffer row pitch can't shear it. Unpadded uploads are unchanged.

## v2.0.2

- **Cutscene lip sync fixed.** In long voiced cutscenes, mouths slowly fell behind the voices. Cutscenes advance by the game's frame counter while voices stream in real time, and the port rounded every near-60 Hz frame to exactly one frame, dropping the leftover time. On phones running slightly under 60 FPS, cutscenes ran slow and drifted. `waitNextFrame()` in `pi_videoinit.c` now keeps the dropped time as a debt and pays it back as one extra step once a full frame has built up, so motion stays smooth and cutscenes stay matched to the audio (measured flat at about 0.04 s over an 85-second scene).
- `native/main.c` is now the file that's actually built (`src/main.c`, with the ADPF frame reporting and Heat Guard code). The copy shipped before was an older, unused one.

## v2.0.1

- **Water reflections need a Snapdragon 8 Elite.** Only 8 Elite-series chips (like the AYN Odin 3) hold 60 FPS with reflections on. An 8 Gen 2 (Red Magic 8 Pro) maxes out its GPU in ThornTail Hollow at any quality or resolution, because reflections redraw the level's geometry a second time. Devices below an 8 Elite get a "Needs a Snapdragon 8 Elite" popup with a Turn On Anyway option, and reflections start off there (turned off once for anyone updating). Detection: `LauncherActivity.reflTier()` (Adreno 8xx = full speed), passed to the game as `FOXHOLLOW_REFL_TIER`.

## v2.0

### PDA Menu
- **Rebuilt menu** with free D-Pad/stick movement, `A` to edit (On/Off rows use left/right, multi-choice settings open a dropdown) and `B` to go back.
- **Tabs:** Graphics, Camera, Character, Controls, Cheats, Mods, Trophies and Quick Save. Graphics, Controls and Quick Save are available to everyone.

### Graphics (live, no restart)
- Resolution scale and performance presets (Battery Saver / Balanced / Max / Custom).
- **FSR Lite upscaler** (new default): a single light sharpening pass drawn straight to the screen. The heavier Edge-Adaptive upscaler is still available.
- Anisotropic filtering, heat guard, aspect ratio (16:9 / 20:9 / 4:3), HD Textures toggle, and a configurable performance overlay.
- **Water reflections on Android** for the first time (floor, water and ice, with quality and strength settings). Weaker and fanless phones get a warning and start with them off.

### Controls and Saves
- Gyro aiming (blaster, C-up, Arwing) with sensitivity and invert options; vibration strength.
- Quick Save: one save-anywhere slot per save file, separate from the memory card.
- Launcher Saves tab: zip export/import of the memory card, quick saves and trophies, with an automatic backup before import.

### Cheats and Mods
- **Hard Mode plays vanilla:** all cheats and helper mods are locked off while it's on.
- **Unlock All Abilities is tied to one save:** it only applies to the save it was turned on for, and only erasing that save removes it.
- Speed Boost up to 3x; cheat-reached trophies no longer unlock.

### Fixes
- **Krystal's staff matches Fox's on every move:** Fox's skeleton is posed every frame with the same animation, and Krystal's staff is placed in her hand exactly where his sits in his.
- Krystal's head no longer gets cut off by cutscene cameras framed for Fox (first-time item pickup), Infinite Health can't be bypassed on Hard Mode, and the launcher no longer overwrites settings changed in-game.

## v1.7.3

### Fixes
- **Disappearing targets with a wider FOV:** with Field of View raised above Default, small far-away objects could vanish. One example is the red target you shoot to open a gate at the final Krazoa Spirit. The game hides objects once they get too small on screen, and a wider FOV makes everything smaller. Objects now appear and disappear at the same distances as at the default FOV, while you keep the wider view.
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

## Extra Options Reference (v2.0)

### Camera
- **Field of View:** Closest / Closer / Default / +10° / +15° / +20° / +25°. The closer settings zoom the lens, so the camera never fights the game's own camera logic.
- **Camera Y-Axis / X-Axis:** Normal or Inverted.
- **360° Cam Sensitivity:** Default, 0.5x, 0.75x, 1.25x, 1.5x, 2x, 2.5x or 3x turn speed for the 360° free camera.

### Character
- **Playable Character:** switch between Fox and Krystal at any time, saved across restarts.
- **Full Cutscene Fur:** Off (Vanilla) or On (Always Full).
- **Krystal in Talking Cutscenes:** when playing as Krystal, voiced cutscenes switch to Fox so his voice and face match, then switch straight back. Can be set to Keep Krystal.

### Controls
- **360° Cam Button:** press any free button (L3, R3, Select, paddles) to bind the 360° free camera toggle. Default: double-tap `R3`. Buttons the game or your button remap already use are refused.
- **C-Menu Button (360°):** in 360° mode, tap it to open the item C-Menu. The C-stick then drives the menu. Tap again or press `B` to close it. Default: `L3`.
- **Free Cam Recenter:** choose the recenter button.
- **Staff Aim Y-Axis / Arwing Y-Axis:** Normal or Inverted.
- **Bottom-Left Radar:** Show or Hidden.

### Cheats
- **Infinite Health:** health refills to full every frame.
- **Arwing Invincibility:** keeps the Arwing's health full and its bombs topped up.
- **Infinite Magic:** magic stays full.
- **Max Resources:** keeps Scarabs, Bomb Spores, Moon Seeds, Fireflies (once you own the Lantern) and Tricky's food topped up.
- **Max Fuel Cells:** keeps fuel cells at 15 for world-map trips.
- **Never Feed Tricky:** Tricky's energy never runs out.
- **Speed Boost:** 1.25x / 1.5x / 2x / 2.5x / 3x running speed on foot.
- **Moon Jump:** hold Z, D-Pad Up, Y or LB (or the on-screen MOON button) to float upward.
- **Climb Speed:** Normal / 2x / 4x for ladders and climbable rock walls, with the animation sped up to match.
- **Perfect Fear Test:** the needle in the Krazoa Test of Fear stays centred in the green; the test still completes and awards the spirit normally.
- **Easy Flame Challenge:** LightFoot Village's timing challenge keeps its first-round green zone every round and the line moves slower.
- **Easy OFP Electric Floor:** the safe path across the electrified floor runs in a straight line.

Any cheat pauses achievement tracking. The Trophies tab shows a red "TRACKING PAUSED" line whenever a cheat is on.

### Mods
- **Hard Mode:** enemies deal 2x or 3x damage, and the game plays vanilla: every cheat and helper mod is locked off until Hard Mode is turned off.
- **One-Hit Kills:** regular enemies go down in one staff hit (bosses keep their phases).
- **Enemy Respawn Delay:** Normal / 2x Longer / 4x Longer / Never for enemies that respawn on a timer.
- **Easier Overhead Hits:** gives staff swings extra upward reach so flying enemies hovering just above you can be hit.
- **Unlock All Abilities:** grants every staff spell, the Firefly Lantern, all Scarab bags, all 12 area maps, 7 hearts, full magic and Tricky's commands. Story items (keys, the Golden Root, Rock Candy, spellstones, spirits) are never touched. It asks you to confirm, then applies only to the save you have loaded. Other saves stay untouched, and the only way to remove it is to erase that save.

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
