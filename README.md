# Pocket-Hollow v1.5 — Open Source Files

This directory contains the complete Android launcher/activity sources and all modified native C/C++ port files for **Pocket-Hollow v1.5**.

## Contents
* `android/` — Complete Android Gradle project configuration, `AndroidManifest.xml`, `res/`, and `java/` sources (`LauncherActivity.java`, `FoxhollowActivity.java`, etc.).
* `native/` — All modified C/C++/header and `CMakeLists.txt` files across `port/`, `game/src/`, `extern/aurora/`, and `src/`, including:
  * **Extra Options PDA Menu & Live Config:** `foxhollow_config.h`, `foxhollow_config.c`, `foxhollow_mods.cpp`, `foxhollow_splash.cpp`, `foxhollow_gallery_ui.cpp`, `foxhollow_autosave.c`
  * **Camera, FOV, Aim & Gameplay Fixes:** `camera.c`, `camcontrol.c`, `player.c`, `tricky.c`, `666_ARWArwing/ARWArwing.c`, `66/66.c`, `68/68.c`
  * **Vulkan / Aurora Renderer, Texture Pack & Audio Shims:** `gpu.cpp`, `frame.cpp`, `pipeline_cache.cpp`, `texture.cpp`, `texture_replacement.cpp`, `regs.cpp`, `vi_shim.c`, `ai_shim.c`, `musyx_output.c`, `dvd.cpp`, `pad.cpp`