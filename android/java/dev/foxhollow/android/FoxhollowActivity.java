package dev.foxhollow.android;
import android.app.ActivityManager; import android.content.*; import android.graphics.*;
import android.graphics.drawable.GradientDrawable; import android.os.*; import android.system.Os;
import android.text.*; import android.text.style.ForegroundColorSpan; import android.util.TypedValue;
import android.view.*; import android.widget.*; import java.io.*; import dev.encounter.borealis.BorealisActivity;

public class FoxhollowActivity extends BorealisActivity { public static native long nativeGetFrameStats();
    static native void nativeSetKrystalSwap(int v);
    static native void nativeSetMoonHeld(int v);
    static native void nativeSetRenderScale(float scale);
    static native void nativeSetHeatGuard(int on); static native void nativeSetFrameRate(int fps, long periodNs); static native void nativeSetVolumes(int master, int music, int voices, int effects, int world, int player, int tricky, int enemy, int menu);
    static native void nativeSetUpscaler(int on);
    static native void nativeSetAniso(int level); static native void nativeSetScreenFilter(int id); static native void nativeSetFilterStrength(int pct); static native void nativeSetFilter2(int id, int pct); static native void nativeSetScreenStyle(int style); static native void nativeQuickRequest(int what); static native int nativeQuickResult(); static native long nativeQuickSaveTime(); static native void nativeSetRumble(int pct);
  static native void nativeSetHdTextures(int on); static native int nativeUnlockAllState(); static native void nativeCMenuButton(); static native void nativeSetCustomTextures(int on); static native int nativeUnlockAllMark();
  static final String REFL_MOD = "dev.foxhollow.reflections";
  static final String[] REFL_Q_IDS = {"low", "medium", "high"}, REFL_Q_NAMES = {"Low", "Medium", "High"};
  // Strength sliders from the PC settings panel, as steps. "Default" = the mod's own value.
  static final String[] REFL_STR_NAMES = {"Recommended", "Off", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"};
  static final double[] REFL_STR_VALS = {-1, 0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0};
  static final String[] REFL_STR_KEYS = {"floorStrength", "waterStrength", "iceStrength"}, REFL_STR_PREFS = {"refl_floor", "refl_water", "refl_ice"};
  static final double[] REFL_STR_DEFAULTS = {0.6, 0.8, 0.9};  // tuned on device: floor keeps its texture, water/ice read as mirrors
  /** Fan-cooled handhelds/gaming phones (Android has no API for this, so by model). */
  static boolean hasActiveCooling() {
    String m = (Build.MANUFACTURER + " " + Build.BRAND + " " + Build.MODEL).toLowerCase();
    return m.contains("odin") || m.contains("ayn") || m.contains("retroid") || m.contains("ayaneo") || m.contains("redmagic")
        || m.contains("red magic") || m.contains("nubia nx") || m.contains("rog phone") || m.contains("asus_ai") || m.contains("anbernic");
  }
  /** Reflection tier: GPU tier (0-2), 3 = Snapdragon 8 Elite-class (Adreno 8xx). Reflections redraw the whole scene; only
   *  8 Elite-class with a fan holds 60 (8 Gen 2 Red Magic 8 Pro drops below 60 in ThornTail Hollow). */
  static boolean reflectionsHeavy(int reflTier) { return reflTier < 3 || !hasActiveCooling(); }
  static String reflWarnTitle(int reflTier) { return reflTier >= 3 ? "Reflections are demanding" : "Needs a Snapdragon 8 Elite"; }
  static String reflWarnText(int reflTier) {
    if (reflTier >= 3) return "This device has no cooling fan. Reflections draw the whole scene a second time, so expect lower FPS, more heat and faster battery drain.";
    return "Reflections only run well on Snapdragon 8 Elite-series chips. On this device they can't hold 60 FPS, even at lower quality or resolution,"
        + " and they add heat and battery drain. You can still turn them on to try them.";
  }
  static double reflStrength(int which, int idx) { idx = Math.max(0, Math.min(REFL_STR_VALS.length - 1, idx)); return idx == 0 ? REFL_STR_DEFAULTS[which] : REFL_STR_VALS[idx]; }
  /** Sets one option in pocket-hollow/mod_config.json (read live by the mod loader every ~0.5 s). */
  static final String AIM_MOD = "com.derneonleon.better-aiming";
  static String readText(File f) {
    try (FileInputStream in = new FileInputStream(f)) { byte[] b = new byte[(int) f.length()]; int o = 0, r; while (o < b.length && (r = in.read(b, o, b.length - o)) > 0) o += r; return new String(b, 0, o, "UTF-8"); } catch (Throwable t) { return ""; }
  }
  boolean betterAimLoaded() {
    if (amUserDir == null || amUserDir.isEmpty()) return false;
    try { return new org.json.JSONObject(readText(new File(amUserDir, "mods/" + AIM_MOD + "/mod.json"))).optBoolean("enabled", false); } catch (Throwable t) { return false; }
  }
  // In-game AIMING tab: one row per option in the Better Aiming mod's mod.json. Values go to mod_config.json,
  // which the game re-reads while running.
  void buildAimRows(LinearLayout list, float d) {
    final File dir = new File(amUserDir); final String[] off = {"Off", "On"};
    final org.json.JSONObject cur;
    { org.json.JSONObject c = null; try { c = new org.json.JSONObject(readText(new File(dir, "mod_config.json"))).optJSONObject(AIM_MOD); } catch (Throwable ignored) {} cur = c != null ? c : new org.json.JSONObject(); }
    pdaSection(list, d, "STAFF");
    aimPick(list, d, dir, cur, "fireAimMode", "Fire Blaster Aim", new String[]{"original", "free", "centered"}, new String[]{"Original", "Free", "Centered"}, 1);
    aimPick(list, d, dir, cur, "freezeAimMode", "Freeze Blast Aim", new String[]{"original", "free", "centered"}, new String[]{"Original", "Free", "Centered"}, 0);
    aimFlag(list, d, dir, cur, "freezeBlastCrosshair", "Freeze Blast Crosshair", false);
    aimFlag(list, d, dir, cur, "directSpellSwitching", "Direct Spell Switching", true);
    aimFlag(list, d, dir, cur, "aimWhileMoving", "Aim While Moving (C-Stick)", false);
    aimFlag(list, d, dir, cur, "blasterHudFix", "Blaster HUD Fix", true);
    aimNum(list, d, dir, cur, "aimSpeed", "Aim Speed", new double[]{0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3, 4, 5}, 1, "x");
    aimNum(list, d, dir, cur, "aimVerticalRangeDegrees", "Aim Vertical Range", new double[]{0, 45, 60, 90, 103, 120, 135, 150, 165, 180}, 135, "\u00B0");
    aimFlag(list, d, dir, cur, "invertAimX", "Invert Aim X", false);
    aimFlag(list, d, dir, cur, "invertAimY", "Invert Aim Y", true);
    pdaSection(list, d, "BINOCULARS");
    aimPick(list, d, dir, cur, "binocularMode", "Binocular Controls", new String[]{"original", "modern"}, new String[]{"Original", "Modern"}, 1);
    aimNum(list, d, dir, cur, "binocularSpeed", "Binocular Speed", new double[]{0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3, 4, 5}, 1, "x");
    aimNum(list, d, dir, cur, "binocularInertia", "Binocular Inertia", new double[]{0, 0.25, 0.5, 0.75, 1, 1.5, 2, 3, 5, 7.5, 10}, 1, "");
    aimNum(list, d, dir, cur, "binocularVerticalRangeDegrees", "Binocular Vertical Range", new double[]{0, 30, 60, 90, 120, 150, 180}, 180, "\u00B0");
    aimFlag(list, d, dir, cur, "invertBinocularX", "Invert Binocular X", false);
    aimFlag(list, d, dir, cur, "invertBinocularY", "Invert Binocular Y", true);
    pdaSection(list, d, "FLIGHT");
    aimNum(list, d, dir, cur, "flightSensitivity", "Flight Sensitivity", new double[]{0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75, 2}, 1, "x");
    aimFlag(list, d, dir, cur, "invertFlightX", "Invert Flight X", false);
    aimFlag(list, d, dir, cur, "invertFlightY", "Invert Flight Y", false);
  }
  void aimFlag(LinearLayout list, float d, File dir, org.json.JSONObject cur, String key, String label, boolean def) {
    gfxRow(list, d, label, new String[]{"Off", "On"}, new int[]{cur.optBoolean(key, def) ? 1 : 0}, v -> writeModConfig(dir, AIM_MOD, key, v == 1), false);
  }
  void aimPick(LinearLayout list, float d, File dir, org.json.JSONObject cur, String key, String label, String[] ids, String[] names, int def) {
    int at = def; String have = cur.optString(key, ids[def]); for (int i = 0; i < ids.length; i++) if (ids[i].equals(have)) at = i;
    gfxRow(list, d, label, names, new int[]{at}, v -> writeModConfig(dir, AIM_MOD, key, ids[v]), false);
  }
  void aimNum(LinearLayout list, float d, File dir, org.json.JSONObject cur, String key, String label, double[] vals, double def, String unit) {
    double have = cur.optDouble(key, def); int at = 0; String[] names = new String[vals.length];
    for (int i = 0; i < vals.length; i++) { names[i] = (vals[i] == Math.rint(vals[i]) ? String.valueOf((int) vals[i]) : String.valueOf(vals[i])) + unit; if (Math.abs(vals[i] - have) < Math.abs(vals[at] - have)) at = i; }
    gfxRow(list, d, label, names, new int[]{at}, v -> writeModConfig(dir, AIM_MOD, key, vals[v]), false);
  }
  static synchronized void writeModConfig(File dir, String mod, String key, Object val) {
    if (dir == null) return;
    try {
      File f = new File(dir, "mod_config.json"); org.json.JSONObject root = new org.json.JSONObject();
      if (f.isFile()) { try (FileInputStream in = new FileInputStream(f)) { byte[] b = new byte[(int) f.length()]; int o = 0, r; while (o < b.length && (r = in.read(b, o, b.length - o)) > 0) o += r; root = new org.json.JSONObject(new String(b, 0, o, "UTF-8")); } catch (Throwable bad) { root = new org.json.JSONObject(); } }
      org.json.JSONObject m = root.optJSONObject(mod); if (m == null) { m = new org.json.JSONObject(); root.put(mod, m); }
      m.put(key, val);
      File tmp = new File(dir, "mod_config.json.tmp");
      try (FileOutputStream out = new FileOutputStream(tmp)) { out.write(root.toString(2).getBytes("UTF-8")); }
      if (!tmp.renameTo(f)) { f.delete(); tmp.renameTo(f); }
    } catch (Throwable ignored) {}
  }
  static final String[] RUMBLE_NAMES = {"Off", "Low", "Medium", "Full"}; static final int[] RUMBLE_PCT = {0, 35, 65, 100}; static native void nativeSetGyro(int on, float yawDeg, float pitchDeg, float fullDeg);
    int lastNativeFrames = -1; long lastStatNs = 0;
  TextView hudView; Handler hudHandler; Choreographer.FrameCallback frameCb;
  long lastFrameNs = 0, secStartNs = 0; int frameCnt = 0, totalFrames = 0; boolean bootCleared = false; float curFps = 0f, curMs = 0f; volatile long cachedKhz = 0; volatile float cachedTemp = 0f; volatile String cachedBat = null; volatile long cachedRamKb = 0L;
  float autoScale = 2.0f; volatile int cachedGpuBusy = -1, cachedGpuMhz = -1; boolean sGpu; boolean sBatLeft; volatile String cachedBatLeft = null; boolean sFps, sFt, sTemp, sBat, sRam, sCpu, isNarrow, touchEnabled, touchHaptics, touchHybrid; float touchScale = 1.0f; int hudPos = 0, hudSize = 1; GcTouchView touchView; PhotoMode photo; final java.util.ArrayList<View> photoHidden = new java.util.ArrayList<>(); android.view.SurfaceView gameSurface() { return mSurface instanceof android.view.SurfaceView ? (android.view.SurfaceView) mSurface : null; } /* Photo mode clears the screen of the on-screen pad, the corner buttons and the stats overlay, and puts them back after. */ void photoChrome(boolean show) { if (!show) { for (View v : new View[]{touchView, aeBtn, cam360Btn, moonBtn, hudView, touchPill, alphaPill, editPill, resetPill}) if (v != null && v.getVisibility() == View.VISIBLE) { v.setVisibility(View.INVISIBLE); photoHidden.add(v); } try { nativeSetTouchPad(0); } catch (Throwable ignored) {} } else { for (View v : photoHidden) v.setVisibility(View.VISIBLE); photoHidden.clear(); } } LinearLayout touchBar; TextView touchPill, alphaPill, editPill, resetPill, aeBtn, cam360Btn, moonBtn; int moonMask = 0; boolean amethystMod = false, l3Down = false, r3Down = false; long lastR3ToggleMs = 0L; boolean r3SwallowUp = false; int prevCamModeBeforeR3 = 0; int cam360Key = KeyEvent.KEYCODE_BUTTON_THUMBR, cmenuKey = KeyEvent.KEYCODE_BUTTON_THUMBL, pendingCMenuKey = 0, swallowUpKey = 0; String amUserDir = null; int[] amVals = (int[]) java.lang.reflect.Array.newInstance(int.class, 42); public static native void nativeSetTouchPad(long p); public static native void nativeSetPhysPad(int m, int en); int physMask = 0; boolean physCustom = false; final int[] kcMap = new int[]{96,97,99,100,102,103,105,108,19,20,21,22}; final int[] gcBits = new int[]{0x0100,0x0200,0x0400,0x0800,0x0040,0x0020,0x0010,0x1000,0x0008,0x0004,0x0001,0x0002};

    void applyGameEdgeToEdge20x9() {
    try {
      getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
      if (Build.VERSION.SDK_INT >= 28) {
        WindowManager.LayoutParams wlp = getWindow().getAttributes();
        wlp.layoutInDisplayCutoutMode = (Build.VERSION.SDK_INT >= 30)
            ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
            : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        getWindow().setAttributes(wlp);
      }
      View dv = getWindow().getDecorView();
      if (dv != null) {
        dv.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN);
      }
    } catch (Throwable ignored) {}
  }
  // Power: the game always runs at 60 FPS, so keep the panel in its 60 Hz mode (same resolution) instead of
  // letting it bounce up to 90/120 Hz. Phones without a 60 Hz mode get their lowest rate >= 59 Hz.
  // AUDIO tab: volumes in steps of 10%, applied at once.
  static final String[] VOL_KEYS = {"vol_master", "vol_music", "vol_voice", "vol_sfx", "vol_world", "vol_player", "vol_tricky", "vol_enemy", "vol_menu"};
  void applyVolumes() { SharedPreferences p = gfxPrefs(); int[] v = new int[9]; for (int k = 0; k < 9; k++) v[k] = Math.max(0, Math.min(10, p.getInt(VOL_KEYS[k], 10))) * 10; try { nativeSetVolumes(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]); } catch (Throwable ignored) {} }
  void volRow(LinearLayout list, float d, String label, String key, boolean first) {
    final String[] names = {"Off", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"};
    gfxRow(list, d, label, names, new int[]{Math.max(0, Math.min(10, gfxPrefs().getInt(key, 10)))}, v -> { gfxPrefs().edit().putInt(key, v).apply(); applyVolumes(); }, first);
  }
  void buildAudioRows(LinearLayout list, float d) {
    pdaSection(list, d, "VOLUME");
    volRow(list, d, "Master Volume", "vol_master", true); volRow(list, d, "Music", "vol_music", false); volRow(list, d, "Voices & Cutscenes", "vol_voice", false); volRow(list, d, "All Sound Effects", "vol_sfx", false);
    pdaSection(list, d, "SOUND EFFECTS");
    volRow(list, d, "Fox, Staff & Arwing", "vol_player", false); volRow(list, d, "Tricky", "vol_tricky", false); volRow(list, d, "Enemies", "vol_enemy", false); volRow(list, d, "World & Ambience", "vol_world", false); volRow(list, d, "Menus & Pickups", "vol_menu", false);
  }
  // Frame rate: 60 (default), 90 or 120, never more than the screen can show.
  static final int[] FPS_VALS = {60, 90, 120};
  float maxScreenHz() { float hz = 60f; try { Display d = getWindowManager().getDefaultDisplay(); Display.Mode cur = d.getMode(); for (Display.Mode m : d.getSupportedModes()) if (m.getPhysicalWidth() == cur.getPhysicalWidth() && m.getPhysicalHeight() == cur.getPhysicalHeight()) hz = Math.max(hz, m.getRefreshRate()); } catch (Throwable ignored) {} return hz; }
  int fpsChoices() { float hz = maxScreenHz(); return hz >= 118f ? 3 : (hz >= 89f ? 2 : 1); }
  int chosenFps() { return FPS_VALS[Math.max(0, Math.min(fpsChoices() - 1, gfxPrefs().getInt("fps_mode", 0)))]; }
  void applyFrameRate() {
    int fps = chosenFps(); float hz = pinDisplay(fps); long period = Math.abs(hz - fps) < fps * 0.01f ? Math.round(1000000000.0 / hz) : 0L;
    setPreferredSurfaceFrameRate(fps);
    try { nativeSetFrameRate(fps, fps == 60 ? 0L : period); } catch (Throwable ignored) {}
  }
  float pinDisplay(int fps) {
    try {
      Display d = getWindowManager().getDefaultDisplay(); Display.Mode cur = d.getMode(); Display.Mode best = null;
      for (Display.Mode m : d.getSupportedModes()) {
        if (m.getPhysicalWidth() != cur.getPhysicalWidth() || m.getPhysicalHeight() != cur.getPhysicalHeight() || m.getRefreshRate() < fps - 1f) continue;
        if (best == null || Math.abs(m.getRefreshRate() - fps) < Math.abs(best.getRefreshRate() - fps)) best = m;
      }
      if (best != null) { WindowManager.LayoutParams lp = getWindow().getAttributes(); lp.preferredDisplayModeId = best.getModeId(); getWindow().setAttributes(lp); return best.getRefreshRate(); }
    } catch (Throwable ignored) {}
    return 0f;
  }
  @Override protected void onResume() { super.onResume(); applyGameEdgeToEdge20x9(); loadGyroPrefs(); applyGyro(); try { nativeSetRumble(RUMBLE_PCT[Math.max(0, Math.min(3, gfxPrefs().getInt("rumble_lvl", 3)))]); } catch (Throwable ignored) {} try { nativeSetScreenFilter(gfxPrefs().getInt("screen_filter", 0)); nativeSetFilterStrength(PhotoMode.strengthPct(gfxPrefs())); applyFilter2(); applyVolumes(); } catch (Throwable ignored) {} }
  @Override protected void onCreate(Bundle savedInstanceState) {
    Intent i = getIntent();
    if (i != null) {
      String[] keys = {"FOXHOLLOW_USER_DIR","FOXHOLLOW_CACHE_DIR","FOXHOLLOW_DISC","FOXHOLLOW_MEMORY_CARD","FOXHOLLOW_AUTOSAVE","FOXHOLLOW_REFLECTIONS","FOXHOLLOW_HD_TEXTURES","FOXHOLLOW_CUSTOM_TEXTURES","FOXHOLLOW_HOLD_A","FOXHOLLOW_BTN_REMAP","FOXHOLLOW_RENDER_SCALE","FOXHOLLOW_SCREEN_STYLE","FOXHOLLOW_FRAME_LIMIT","FOXHOLLOW_VSYNC","FOXHOLLOW_ANISO","FOXHOLLOW_RENDERER","FOXHOLLOW_LANGUAGE","FOXHOLLOW_DEBUG","FOXHOLLOW_HEAT_GUARD","FOXHOLLOW_UPSCALER"};
      for (String k : keys) { String v = i.getStringExtra(k); if (v != null && !v.isEmpty()) try { Os.setenv(k, v, true); } catch (Throwable ignored) {} } try { boolean rm = getPackageName().endsWith(".remaster"); Os.setenv("FOXHOLLOW_REMASTER", rm ? "1" : "0", true); if (rm) { Os.setenv("FOXHOLLOW_TEXLOG", "1", true); Os.setenv("FOXHOLLOW_TEXTURE_DUMPS", "1", true); } } catch (Throwable ignored) {}
      try { Os.setenv("FOXHOLLOW_SHOW_FPS", "0", true); Os.setenv("FOXHOLLOW_SHOW_TEMP", "0", true); } catch (Throwable ignored) {}
      String r = i.getStringExtra("FOXHOLLOW_RENDERER"); if (r != null && !r.isEmpty()) try { Os.setenv("FOXHOLLOW_BACKEND", r, true); } catch (Throwable ignored) {}
      String icd = i.getStringExtra("CUSTOM_VK_ICD"); if (icd != null && !icd.isEmpty()) try { Os.setenv("VK_ICD_FILENAMES", icd, true); Os.setenv("VK_DRIVER_FILES", icd, true); } catch (Throwable ignored) {}
      sFps = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_FPS")); sFt = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_FRAMETIME"));
      sTemp = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_TEMP")); sBat = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_BATTERY")); sBatLeft = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).getBoolean("show_batleft", false);
      sRam = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_RAM")); sCpu = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_CPU_FREQ")); sGpu = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_GPU")); try { autoScale = Float.parseFloat(i.getStringExtra("FOXHOLLOW_AUTO_SCALE")); } catch (Throwable ignored) {} amUserDir = i.getStringExtra("FOXHOLLOW_USER_DIR"); amethystMod = "1".equals(i.getStringExtra("FOXHOLLOW_AMETHYST_MOD")); if (amethystMod) { SharedPreferences ap = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); for (int k = 0; k < 42; k++) { int av = ap.getInt("am_" + k, k == 2 ? 1 : 0); if (k == 2 && (av < 0 || av > 1)) av = 1; java.lang.reflect.Array.setInt(amVals, k, av); } java.lang.reflect.Array.setInt(amVals, 1, 0); ap.edit().putInt("am_1", 0).apply(); cam360Key = ap.getInt("cam360_key", KeyEvent.KEYCODE_BUTTON_THUMBR); cmenuKey = ap.getInt("cmenu_key", KeyEvent.KEYCODE_BUTTON_THUMBL); lastR3ToggleMs = 0L; writeAmethystCfg(); try { nativeSetKrystalSwap(java.lang.reflect.Array.getInt(amVals, 12)); } catch (Throwable ignored) {} }
      try { hudPos = Integer.parseInt(i.getStringExtra("FOXHOLLOW_STAT_POS")); } catch (Throwable ignored) {}
      try { hudSize = Integer.parseInt(i.getStringExtra("FOXHOLLOW_STAT_SIZE")); } catch (Throwable ignored) {}
    }
    isNarrow = i != null && "narrow".equals(i.getStringExtra("FOXHOLLOW_SCREEN_STYLE")); touchEnabled = i != null && "1".equals(i.getStringExtra("FOXHOLLOW_TOUCH_CONTROLS")); touchHybrid = i != null && "1".equals(i.getStringExtra("FOXHOLLOW_TOUCH_HYBRID")); SharedPreferences cp = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); physCustom = cp.getBoolean("kc_custom", false); for(int k=0;k<12;k++) java.lang.reflect.Array.setInt(kcMap,k,cp.getInt("kc_"+k,java.lang.reflect.Array.getInt(kcMap,k))); validateCamKeys(); touchHaptics = i == null || !"0".equals(i.getStringExtra("FOXHOLLOW_TOUCH_HAPTICS")); try { String sc = i != null ? i.getStringExtra("FOXHOLLOW_TOUCH_SCALE") : null; if (sc != null) touchScale = Float.parseFloat(sc); } catch (Throwable ignored) {}
    try { Os.setenv("FOXHOLLOW_FRAME_LIMIT", String.valueOf(chosenFps()), true); } catch (Throwable ignored) {} super.onCreate(savedInstanceState); applyFrameRate(); applyVolumes(); try { startAchievementPoll(); } catch (Throwable ignored) {} if (amethystMod) { try { nativeSetKrystalSwap(java.lang.reflect.Array.getInt(amVals, 12) != 0 ? 1 : 0); } catch (Throwable ignored) {} } applyGameEdgeToEdge20x9(); try { getWindow().getDecorView().requestUnbufferedDispatch(InputDevice.SOURCE_ANY); } catch (Throwable ignored) {} if (Build.VERSION.SDK_INT >= 24) { try { getWindow().setSustainedPerformanceMode(true); } catch (Throwable ignored) {} }
    {  // 4:3 shrinks the game surface; the listener stays on so the aspect can be changed live from the menu
      getWindow().getDecorView().setBackgroundColor(0xFF000000);
      View dv = getWindow().getDecorView(); dv.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or2, ob) -> applyNarrowSurface(dv)); if (isNarrow) dv.post(() -> applyNarrowSurface(dv));
    }
    getWindow().getDecorView().post(() -> { try { startBootGuardWatchdog(); } catch (Throwable ignored) {} }); if (sFps || sFt || sTemp || sBat || sBatLeft || sRam || sCpu || sGpu) getWindow().getDecorView().post(() -> { try { setupHudOverlay(); } catch (Throwable ignored) {} }); getWindow().getDecorView().post(() -> { try { setupTouchOverlay(); } catch (Throwable ignored) {} }); getWindow().getDecorView().post(() -> { try { setupAmethystButton(); } catch (Throwable ignored) {} });
  }
  void startBootGuardWatchdog() {
    final Handler bgH = new Handler(Looper.getMainLooper());
    bgH.postDelayed(new Runnable() { @Override public void run() {
      try {
        int f = (int)(nativeGetFrameStats() >>> 32);
        if (!bootCleared && f > 30) {
          bootCleared = true;
          String cd = getIntent().getStringExtra("FOXHOLLOW_CACHE_DIR");
          if (cd != null) { new File(cd, "boot_guard.flag").delete(); new File(cd, "boot_guard_vk.flag").delete(); } new File(getCacheDir(), "boot_guard.flag").delete(); new File(getCacheDir(), "boot_guard_vk.flag").delete(); getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("boot_fail_streak", 0).apply();
          return;
        }
      } catch (Throwable ignored) {}
      if (!isFinishing() && !bootCleared) bgH.postDelayed(this, 500);
    } }, 500);
  }
  // GPU load/clock for the overlay. Adreno (kgsl) and Samsung (/sys/kernel/gpu) nodes; Mali phones
  // that hide these just don't show the GPU segment.
  static String readLine1(String path) { try (BufferedReader br = new BufferedReader(new FileReader(path))) { String l = br.readLine(); return l == null ? null : l.trim(); } catch (Throwable t) { return null; } }
  static int leadingInt(String v) { if (v == null) return -1; int n = 0, k = 0; while (k < v.length() && Character.isDigit(v.charAt(k))) { n = n * 10 + (v.charAt(k) - '0'); k++; } return k == 0 ? -1 : n; }
  void readGpuStats() {
    int busy = leadingInt(readLine1("/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage"));
    if (busy < 0) busy = leadingInt(readLine1("/sys/kernel/gpu/gpu_busy"));
    if (busy < 0) busy = leadingInt(readLine1("/sys/class/misc/mali0/device/utilization"));
    int mhz = leadingInt(readLine1("/sys/kernel/gpu/gpu_clock"));
    if (mhz < 0) { int hz = leadingInt(readLine1("/sys/class/kgsl/kgsl-3d0/gpuclk")); if (hz > 0) mhz = hz / 1000000; }
    if (mhz < 0) { int hz = leadingInt(readLine1("/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq")); if (hz > 0) mhz = hz / 1000000; }
    cachedGpuBusy = busy; cachedGpuMhz = mhz;
  }

  // ---- Live graphics settings (in-game menu GRAPHICS tab). Values are saved to the launcher's prefs so the
  // launcher and the next launch match what was picked in game.
  static final String[] GFX_SCALE_NAMES = {"Auto", "4.0x", "3.0x", "2.5x", "2.0x", "1.5x", "1.0x"};
  static final float[] GFX_SCALES = {0f, 4.0f, 3.0f, 2.5f, 2.0f, 1.5f, 1.0f};
  static final String[] GFX_FSR_NAMES = {"Off", "Ultra Quality", "Quality", "Balanced", "Performance"};
  static final float[] GFX_FSR_RATIO = {1.0f, 1.3f, 1.5f, 1.7f, 2.0f};
  static final String[] GFX_ANISO_NAMES = {"16x", "8x", "4x", "2x", "1x"};
  static final int[] GFX_ANISO = {16, 8, 4, 2, 1};
  // ---- Gyro aiming: integrate the gyroscope into yaw/pitch (screen space) and hand it to the game. ----
  static final String[] GYRO_SENS_NAMES = {"Low", "Medium", "High", "Very High"}; static final float[] GYRO_FULL_DEG = {30f, 20f, 12f, 8f};
  boolean gyroOn = false, gyroInvY = false, gyroInvX = false; int gyroSens = 1; float gyroYaw = 0f, gyroPitch = 0f; long gyroLastNs = 0;
  android.hardware.SensorManager gyroSm; android.hardware.SensorEventListener gyroL;
  int gyroFlags() { return 1 | (gyroInvX ? 2 : 0) | (gyroInvY ? 4 : 0); }
  void loadGyroPrefs() { SharedPreferences p = gfxPrefs(); gyroOn = p.getBoolean("gyro_on", false); gyroInvY = p.getBoolean("gyro_inv_y", false); gyroInvX = p.getBoolean("gyro_inv_x", false); gyroSens = Math.max(0, Math.min(3, p.getInt("gyro_sens", 1))); }
  void applyGyro() {
    if (gyroSm == null) gyroSm = (android.hardware.SensorManager) getSystemService(SENSOR_SERVICE);
    if (gyroL != null) { gyroSm.unregisterListener(gyroL); gyroL = null; }
    try { nativeSetGyro(0, 0f, 0f, GYRO_FULL_DEG[gyroSens]); } catch (Throwable t) {}
    if (!gyroOn || gyroSm == null) return;
    android.hardware.Sensor g = gyroSm.getDefaultSensor(android.hardware.Sensor.TYPE_GYROSCOPE); if (g == null) return;
    gyroLastNs = 0;
    gyroL = new android.hardware.SensorEventListener() {
      @Override public void onSensorChanged(android.hardware.SensorEvent ev) {
        if (gyroLastNs == 0) { gyroLastNs = ev.timestamp; return; }
        float dt = (ev.timestamp - gyroLastNs) * 1e-9f; gyroLastNs = ev.timestamp; if (dt <= 0f || dt > 0.1f) return;
        float wx = ev.values[0], wy = ev.values[1], sx, sy;  // device axes -> screen axes for the current rotation
        int rot = getWindowManager().getDefaultDisplay().getRotation();
        if (rot == Surface.ROTATION_90) { sx = wy; sy = -wx; } else if (rot == Surface.ROTATION_270) { sx = -wy; sy = wx; } else if (rot == Surface.ROTATION_180) { sx = -wx; sy = -wy; } else { sx = wx; sy = wy; }
        final float R2D = 57.29578f;
        gyroYaw += -sy * dt * R2D;   // turn the phone right = aim right
        gyroPitch += sx * dt * R2D;  // tilt the top edge back = aim up
        try { nativeSetGyro(gyroFlags(), gyroYaw, gyroPitch, GYRO_FULL_DEG[gyroSens]); } catch (Throwable t) {}
      }
      @Override public void onAccuracyChanged(android.hardware.Sensor s2, int a) {}
    };
    gyroSm.registerListener(gyroL, g, android.hardware.SensorManager.SENSOR_DELAY_GAME);
  }
  @Override protected void onPause() { super.onPause(); if (photo != null) photo.exit(); if (gyroSm != null && gyroL != null) { gyroSm.unregisterListener(gyroL); gyroL = null; } }
  SharedPreferences gfxPrefs() { return getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); }
  void applyLiveScale() {
    SharedPreferences p = gfxPrefs(); int si = Math.max(0, Math.min(6, p.getInt("o0", 0))); int fm = Math.max(0, Math.min(4, p.getInt("fsr_mode", 0)));
    float base = si == 0 ? autoScale : java.lang.reflect.Array.getFloat(GFX_SCALES, si); float eff = base;
    if (fm > 0) eff = Math.max(1.0f, Math.round(base / java.lang.reflect.Array.getFloat(GFX_FSR_RATIO, fm) * 100f) / 100f);
    try { nativeSetUpscaler(fm > 0 ? (p.getInt("fsr_sharp", 0) == 1 ? 1 : 2) : 0); nativeSetRenderScale(eff); } catch (Throwable ignored) {}
  }
  // Re-apply overlay position/size to the live overlay.
  void applyHudLayout() {
    if (hudView == null) return; final float d = getResources().getDisplayMetrics().density;
    hudView.setTextSize(TypedValue.COMPLEX_UNIT_SP, hudSize == 0 ? 9.5f : (hudSize == 2 ? 13f : 11f));
    int grav = hudPos == 1 ? (Gravity.TOP | Gravity.END) : hudPos == 2 ? (Gravity.BOTTOM | Gravity.START) : hudPos == 3 ? (Gravity.BOTTOM | Gravity.END) : (Gravity.TOP | Gravity.START);
    ViewGroup.LayoutParams cur = hudView.getLayoutParams(); if (cur instanceof FrameLayout.LayoutParams) { FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) cur; lp.gravity = grav; hudView.setLayoutParams(lp); }
  }
  void ensureHud() { if (hudView == null && (sFps || sFt || sTemp || sBat || sBatLeft || sRam || sCpu || sGpu)) { try { setupHudOverlay(); } catch (Throwable ignored) {} } }
  // One row = label + value cycled with A / D-pad left-right (same look as the other PDA rows).
  // PC-style dropdown for a menu row: every choice listed, current one highlighted and focused.
  // D-pad/stick up/down moves, A picks, B (or Back / tapping outside) closes without changing anything.
  void showChoiceDropdown(View anchor, String[] names, int curIdx, java.util.function.IntConsumer pick) {
    final float d = getResources().getDisplayMetrics().density;
    LinearLayout menu = new LinearLayout(this); menu.setOrientation(LinearLayout.VERTICAL); menu.setPadding(Math.round(5f*d), Math.round(5f*d), Math.round(5f*d), Math.round(5f*d));
    GradientDrawable mbg = new GradientDrawable(); mbg.setColor(0xF2071526); mbg.setCornerRadius(5f*d); mbg.setStroke(Math.max(1, Math.round(1.6f*d)), 0xFF38BDF8); menu.setBackground(mbg);
    ScrollView sv = new ScrollView(this); sv.addView(menu);
    final android.widget.PopupWindow pop = new android.widget.PopupWindow(sv, -2, -2, true); pop.setElevation(14f*d); pop.setOutsideTouchable(true);
    TextView focusMe = null;
    for (int k = 0; k < names.length; k++) {
      final int pickIdx = k; boolean sel = k == curIdx; TextView it = new TextView(this);
      it.setText((sel ? "\u25CF  " : "     ") + names[k]); it.setTextColor(sel ? 0xFFFACC15 : 0xFFE0F2FE); it.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); it.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
      it.setPadding(Math.round(12f*d), Math.round(7f*d), Math.round(18f*d), Math.round(7f*d)); it.setFocusable(true); it.setFocusableInTouchMode(true); it.setClickable(true); it.setBackground(amRowBg(d));
      it.setOnClickListener(v -> { pop.dismiss(); if (pickIdx != curIdx) pick.accept(pickIdx); });
      it.setOnKeyListener((v, kc, ev) -> { if (ev.getAction() == KeyEvent.ACTION_DOWN && (kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK)) { pop.dismiss(); return true; } return kc == KeyEvent.KEYCODE_DPAD_LEFT || kc == KeyEvent.KEYCODE_DPAD_RIGHT; });
      LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2); lp.bottomMargin = Math.round(3f*d); menu.addView(it, lp); if (sel) focusMe = it;
    }
    final View first = focusMe != null ? focusMe : menu.getChildAt(0);
    // Place it ourselves: under the row if it fits, otherwise above it, and always fully on screen.
    View host = anchor.getRootView(); int scrH = host.getHeight() > 0 ? host.getHeight() : getResources().getDisplayMetrics().heightPixels; int scrW = host.getWidth() > 0 ? host.getWidth() : getResources().getDisplayMetrics().widthPixels;
    int margin = Math.round(8f*d), gap = Math.round(2f*d), maxH = Math.round(scrH * 0.6f);
    sv.measure(View.MeasureSpec.UNSPECIFIED, View.MeasureSpec.UNSPECIFIED); int popW = sv.getMeasuredWidth(), popH = Math.min(sv.getMeasuredHeight(), maxH); pop.setHeight(popH); pop.setWidth(popW);
    int[] at = new int[2]; anchor.getLocationInWindow(at); int below = at[1] + anchor.getHeight() + gap, above = at[1] - gap - popH;
    int y = below + popH <= scrH - margin ? below : (above >= margin ? above : Math.max(margin, scrH - margin - popH));
    int x = Math.max(margin, Math.min(at[0] + anchor.getWidth() - popW, scrW - margin - popW));
    pop.showAtLocation(host, Gravity.TOP | Gravity.START, x, y); first.post(() -> { first.requestFocus(); });
  }

  // PDA-styled confirm popup (same look as the dropdowns). B/Back = cancel.
  static void pdaConfirm(android.app.Activity a, View anchor, String title, String msg, String okLabel, String cancelLabel, Runnable onOk, Runnable onCancel) {
    final float d = a.getResources().getDisplayMetrics().density;
    LinearLayout box = new LinearLayout(a); box.setOrientation(LinearLayout.VERTICAL); box.setPadding(Math.round(16f*d), Math.round(12f*d), Math.round(16f*d), Math.round(12f*d));
    GradientDrawable bg = new GradientDrawable(); bg.setColor(0xF2071526); bg.setCornerRadius(5f*d); bg.setStroke(Math.max(1, Math.round(1.6f*d)), 0xFF38BDF8); box.setBackground(bg);
    TextView t = new TextView(a); t.setText("⚠  " + title.toUpperCase()); t.setTextColor(0xFFF59E0B); t.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f); t.setLetterSpacing(0.06f);
    box.addView(t);
    TextView m = new TextView(a); m.setText(msg); m.setTextColor(0xFFE0F2FE); m.setTypeface(Typeface.MONOSPACE); m.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); m.setLineSpacing(3f*d, 1f);
    m.setPadding(0, Math.round(8f*d), 0, Math.round(12f*d)); box.addView(m);
    LinearLayout btns = new LinearLayout(a); btns.setOrientation(LinearLayout.HORIZONTAL); box.addView(btns, new LinearLayout.LayoutParams(-1, -2));
    int scrW = a.getResources().getDisplayMetrics().widthPixels;
    final android.widget.PopupWindow pop = new android.widget.PopupWindow(box, Math.min(Math.round(520f*d), scrW - Math.round(32f*d)), -2, true); pop.setElevation(14f*d);
    final boolean[] done = {false};
    pop.setOnDismissListener(() -> { if (!done[0]) { done[0] = true; if (onCancel != null) onCancel.run(); } });
    TextView okB = null;
    for (int k = 0; k < 2; k++) {
      final boolean ok = k == 1; TextView b = new TextView(a); b.setText(ok ? okLabel : cancelLabel); b.setGravity(Gravity.CENTER);
      b.setTextColor(ok ? 0xFFFACC15 : 0xFFE0F2FE); b.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
      b.setPadding(Math.round(12f*d), Math.round(8f*d), Math.round(12f*d), Math.round(8f*d)); b.setFocusable(true); b.setFocusableInTouchMode(true); b.setClickable(true); b.setBackground(amRowBg(d));
      b.setOnClickListener(v -> { done[0] = true; pop.dismiss(); Runnable r = ok ? onOk : onCancel; if (r != null) r.run(); });
      b.setOnKeyListener((v, kc, ev) -> { if (ev.getAction() == KeyEvent.ACTION_DOWN && (kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK)) { pop.dismiss(); return true; } return false; });
      LinearLayout.LayoutParams bl = new LinearLayout.LayoutParams(0, -2, 1f); if (k == 1) bl.leftMargin = Math.round(8f*d); btns.addView(b, bl); if (ok) okB = b;
    }
    final View first = okB;
    pop.showAtLocation(anchor.getRootView(), Gravity.CENTER, 0, 0); first.post(first::requestFocus);
  }

  // Section header inside a PDA tab.
  void pdaSection(LinearLayout list, float d, String text) {
    TextView h = new TextView(this); h.setText("▸ " + text); h.setTag("hdr"); h.setTextColor(0xFF38BDF8); h.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); h.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); h.setLetterSpacing(0.08f);
    h.setPadding(Math.round(2f*d), Math.round(list.getChildCount() > 1 ? 8f*d : 2f*d), 0, Math.round(4f*d)); list.addView(h);
  }
  // Re-flows a tab's rows into two columns so more fits on screen. Headers, notes and rows tagged "full" span the width.
  void pdaGridify(LinearLayout list, float d) {
    int n = list.getChildCount(); if (n == 0) return; View[] kids = new View[n]; for (int i = 0; i < n; i++) kids[i] = list.getChildAt(i);
    View focused = list.findFocus(); list.removeAllViews(); LinearLayout pair = null; int gap = Math.round(6f*d);
    for (View k : kids) {
      boolean cell = (k instanceof LinearLayout) && k.isFocusable() && !"full".equals(k.getTag());
      if (!cell) { pair = null; k.setLayoutParams(new LinearLayout.LayoutParams(-1, -2)); if ("full".equals(k.getTag())) { LinearLayout.LayoutParams fl = new LinearLayout.LayoutParams(-1, -2); fl.bottomMargin = Math.round(5f*d); k.setLayoutParams(fl); } list.addView(k); continue; }
      if (pair == null || pair.getChildCount() == 2) { pair = new LinearLayout(this); pair.setOrientation(LinearLayout.HORIZONTAL); list.addView(pair, new LinearLayout.LayoutParams(-1, -2)); }
      LinearLayout.LayoutParams cl = new LinearLayout.LayoutParams(0, -2, 1f); cl.bottomMargin = Math.round(5f*d); if (pair.getChildCount() == 1) cl.leftMargin = gap; else cl.rightMargin = 0;
      pair.addView(k, cl);
    }
    if (pair != null && pair.getChildCount() == 1) { View spacer = new View(this); LinearLayout.LayoutParams sl = new LinearLayout.LayoutParams(0, 1, 1f); sl.leftMargin = gap; pair.addView(spacer, sl); }
    if (focused != null) focused.requestFocus();
  }
  // Open: the panel grows out of the bottom centre of the screen (a loose take on the macOS restore) on one
  // ease-out-expo curve, starting a little wider than tall so it stretches into place. The panel is drawn as a single
  // cached GPU layer while it moves and nothing inside it animates, so every frame is just a cheap transform;
  // only the dim behind it fades (never the whole window, which would force a full-screen offscreen pass).
  static final android.view.animation.Interpolator PDA_OPEN = new android.view.animation.PathInterpolator(0.16f, 1f, 0.3f, 1f);
  static final android.view.animation.Interpolator PDA_CLOSE = new android.view.animation.PathInterpolator(0.55f, 0f, 0.85f, 0.25f);
  // Shows a dialog without ever bringing up the navigation bar / gesture handle: the window is drawn edge to edge,
  // bars are hidden while it is still non-focusable, and only then does it take focus (focus is what makes Android
  // reveal the bars).
  void immersiveShow(android.app.Dialog dlg) {
    Window w = dlg.getWindow(); if (w == null) { dlg.show(); return; }
    w.setFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE, WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
    w.addFlags(WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS | WindowManager.LayoutParams.FLAG_FULLSCREEN);
    w.setNavigationBarColor(0); w.setStatusBarColor(0);
    if (Build.VERSION.SDK_INT >= 28) { WindowManager.LayoutParams a = w.getAttributes(); a.layoutInDisplayCutoutMode = Build.VERSION.SDK_INT >= 30 ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES; w.setAttributes(a); }
    if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
    w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    dlg.show();
    if (Build.VERSION.SDK_INT >= 30) { android.view.WindowInsetsController c = w.getInsetsController(); if (c != null) { c.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); c.hide(android.view.WindowInsets.Type.systemBars()); } }
    w.clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
  }
  static void pdaFadeDim(View root, int fromA, int toA, long delay, long dur) {
    final android.graphics.drawable.Drawable bg = root.getBackground(); if (bg == null) return; bg.setAlpha(fromA);
    android.animation.ValueAnimator va = android.animation.ValueAnimator.ofInt(fromA, toA); va.setStartDelay(delay); va.setDuration(dur);
    va.setInterpolator(new android.view.animation.DecelerateInterpolator()); va.addUpdateListener(an -> bg.setAlpha((Integer) an.getAnimatedValue())); va.start();
  }
  // Where the small panel sits at the start/end: its centre just above the bottom edge of the screen.
  static float pdaDockOffset(View root, View card, float startScaleY) {
    float screenBottomFromCentre = root.getHeight() / 2f;                // card is centred in the full-screen root
    return screenBottomFromCentre - card.getHeight() * startScaleY / 2f;  // small panel's bottom touches the screen bottom
  }
  static final float PDA_SX = 0.14f, PDA_SY = 0.07f;
  // Rise: position glides up from the bottom middle on a soft ease-out while the size grows on a slightly faster
  // ease-out, so it reads as "comes up from the bottom and opens" rather than "pops out of the centre".
  static final android.view.animation.Interpolator PDA_RISE = new android.view.animation.PathInterpolator(0.22f, 0.75f, 0.3f, 1f);
  static final android.view.animation.Interpolator PDA_GROW = new android.view.animation.PathInterpolator(0.3f, 0.6f, 0.2f, 1f);
  static final android.view.animation.Interpolator PDA_SINK = new android.view.animation.PathInterpolator(0.5f, 0f, 0.9f, 0.4f);
  void pdaPowerOn(View root, View card, View[] parts, int cardH, float d) {
    card.setAlpha(0f); if (root.getBackground() != null) root.getBackground().setAlpha(0);
    final boolean[] started = {false};
    // Safety net: if the first frame hook never fires (seen on the first open after boot), show the menu anyway.
    card.postDelayed(() -> { if (card.getTag() == null && card.getAlpha() < 1f && !started[0]) { card.setAlpha(1f); card.setScaleX(1f); card.setScaleY(1f); card.setTranslationY(0f); if (root.getBackground() != null) root.getBackground().setAlpha(255); } }, 700);
    card.getViewTreeObserver().addOnPreDrawListener(new android.view.ViewTreeObserver.OnPreDrawListener() {
      @Override public boolean onPreDraw() {
        card.getViewTreeObserver().removeOnPreDrawListener(this);
        if (started[0]) return true; started[0] = true;
        card.setPivotX(card.getWidth() / 2f); card.setPivotY(card.getHeight() / 2f);
        card.setScaleX(PDA_SX); card.setScaleY(PDA_SY); card.setTranslationY(pdaDockOffset(root, card, PDA_SY));
        card.setLayerType(View.LAYER_TYPE_HARDWARE, null);
        android.animation.ObjectAnimator rise = android.animation.ObjectAnimator.ofFloat(card, View.TRANSLATION_Y, card.getTranslationY(), 0f); rise.setInterpolator(PDA_RISE); rise.setDuration(480);
        android.animation.ObjectAnimator gx = android.animation.ObjectAnimator.ofFloat(card, View.SCALE_X, PDA_SX, 1f); gx.setInterpolator(PDA_GROW); gx.setDuration(480);
        android.animation.ObjectAnimator gy = android.animation.ObjectAnimator.ofFloat(card, View.SCALE_Y, PDA_SY, 1f); gy.setInterpolator(PDA_GROW); gy.setDuration(500);
        android.animation.ObjectAnimator fa = android.animation.ObjectAnimator.ofFloat(card, View.ALPHA, 0f, 1f); fa.setInterpolator(new android.view.animation.LinearInterpolator()); fa.setDuration(120);
        android.animation.AnimatorSet set = new android.animation.AnimatorSet(); set.playTogether(rise, gx, gy, fa);
        set.addListener(new android.animation.AnimatorListenerAdapter() { @Override public void onAnimationEnd(android.animation.Animator an) { card.setLayerType(View.LAYER_TYPE_NONE, null); } });
        set.start();
        pdaFadeDim(root, 0, 255, 0, 360);
        return true;
      }
    });
  }
  void pdaPowerOff(android.app.Dialog dlg, View root, View card, View[] parts) {
    if (card.getTag() != null) return; card.setTag("closing");
    card.animate().cancel(); card.setPivotX(card.getWidth() / 2f); card.setPivotY(card.getHeight() / 2f);
    card.setLayerType(View.LAYER_TYPE_HARDWARE, null);
    android.animation.ObjectAnimator sink = android.animation.ObjectAnimator.ofFloat(card, View.TRANSLATION_Y, card.getTranslationY(), pdaDockOffset(root, card, PDA_SY)); sink.setInterpolator(PDA_SINK); sink.setDuration(300);
    android.animation.ObjectAnimator sx = android.animation.ObjectAnimator.ofFloat(card, View.SCALE_X, card.getScaleX(), PDA_SX); sx.setInterpolator(PDA_SINK); sx.setDuration(290);
    android.animation.ObjectAnimator sy = android.animation.ObjectAnimator.ofFloat(card, View.SCALE_Y, card.getScaleY(), PDA_SY); sy.setInterpolator(PDA_SINK); sy.setDuration(280);
    android.animation.ObjectAnimator fa = android.animation.ObjectAnimator.ofFloat(card, View.ALPHA, card.getAlpha(), 0f); fa.setStartDelay(190); fa.setDuration(110);
    android.animation.AnimatorSet set = new android.animation.AnimatorSet(); set.playTogether(sink, sx, sy, fa);
    set.addListener(new android.animation.AnimatorListenerAdapter() { @Override public void onAnimationEnd(android.animation.Animator an) { try { dlg.dismiss(); } catch (Throwable ignored) {} } });
    set.start();
    pdaFadeDim(root, 255, 0, 40, 260);
  }

  final java.util.Set<View> pdaToggleRows = java.util.Collections.newSetFromMap(new java.util.WeakHashMap<>());
  // PDA controls: free D-pad/stick movement; A on an On/Off row enters edit mode (left/right change it, B/A leave),
  // A on a multi-choice row opens its dropdown. Touch taps still flip On/Off rows directly.
  final View[] pdaEditRow = {null}; final TextView[] pdaEditTv = {null};
  static String pdaPlain(CharSequence t) { return t.toString().replace("\u25C2 ", "").replace(" \u25B8", ""); }
  void pdaDecorate(TextView tv) { String t = pdaPlain(tv.getText()); tv.setText(tv == pdaEditTv[0] ? "\u25C2 " + t + " \u25B8" : t); }
  void pdaEnterEdit(View row, TextView tv) { pdaExitEdit(); pdaEditRow[0] = row; pdaEditTv[0] = tv; row.setActivated(true); pdaDecorate(tv); }
  void pdaExitEdit() { View r = pdaEditRow[0]; TextView t = pdaEditTv[0]; pdaEditRow[0] = null; pdaEditTv[0] = null; if (r != null) r.setActivated(false); if (t != null) pdaDecorate(t); }
  // Amethyst rows: 2 choices show the plain value, more show "value ▾".
  void amFix(TextView tv, String[] c) {
    String t = pdaPlain(tv.getText());
    tv.setText(c != null && c.length > 2 ? t + " \u25BE" : t); if (tv == pdaEditTv[0]) pdaDecorate(tv);
  }
  TextView gfxRow(LinearLayout list, float d, String label, final String[] names, final int[] cur, final java.util.function.IntConsumer onSet, boolean first) {
    LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setClickable(true); row.setBackground(amRowBg(d));
    row.setPadding(Math.round(12f*d), Math.round(7f*d), Math.round(12f*d), Math.round(7f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(5f*d);
    TextView lk = new TextView(this); lk.setText(label); lk.setTextColor(0xFFE0F2FE); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
    final TextView tv = new TextView(this); tv.setTextColor(0xFFFACC15); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
    final boolean dropdown = names.length > 2; if (!dropdown) pdaToggleRows.add(row);
    final Runnable show = () -> tv.setText(dropdown ? names[cur[0]] + " ▾" : names[cur[0]]); show.run();
    final java.util.function.IntConsumer step = delta -> { int n = names.length; cur[0] = (cur[0] + delta + n) % n; show.run(); if (tv == pdaEditTv[0]) pdaDecorate(tv); onSet.accept(cur[0]); };
    if (dropdown) row.setOnClickListener(v -> showChoiceDropdown(tv, names, cur[0], j2 -> step.accept(j2 - cur[0])));
    else row.setOnClickListener(v -> { if (v.isInTouchMode()) step.accept(1); else if (pdaEditRow[0] == v) pdaExitEdit(); else pdaEnterEdit(v, tv); });
    row.setOnKeyListener((v, kc, ev) -> { if (kc == KeyEvent.KEYCODE_DPAD_LEFT || kc == KeyEvent.KEYCODE_DPAD_RIGHT) { if (!dropdown && ev.getAction() == KeyEvent.ACTION_DOWN) step.accept(kc == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : 1); return true; } return false; });
    row.addView(lk); row.addView(tv); list.addView(row, rlp); if (first) row.post(row::requestFocus);
    return tv;
  }
  // A PDA row that runs an action on A / tap (no choices). Returns the value text so it can show status.
  TextView pdaActionRow(LinearLayout list, float d, String label, String value, boolean first, Runnable onA) {
    LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setClickable(true); row.setBackground(amRowBg(d)); row.setTag("full");
    row.setPadding(Math.round(12f*d), Math.round(11f*d), Math.round(12f*d), Math.round(11f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(6f*d);
    TextView lk = new TextView(this); lk.setText(label); lk.setTextColor(0xFFE0F2FE); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
    TextView tv = new TextView(this); tv.setText(value); tv.setTextColor(0xFFFACC15); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
    row.setOnClickListener(v -> onA.run()); row.addView(lk); row.addView(tv); list.addView(row, rlp); if (first) row.post(row::requestFocus);
    return tv;
  }
  static String qsWhen(long t) {
    if (t <= 0) return "EMPTY";
    long ago = System.currentTimeMillis() / 1000L - t;
    String clock = new java.text.SimpleDateFormat("h:mm a", java.util.Locale.US).format(new java.util.Date(t * 1000L));
    if (ago < 60) return "SAVED JUST NOW";
    if (ago < 3600) return "SAVED " + (ago / 60) + " MIN AGO  (" + clock + ")";
    if (ago < 86400) return "SAVED " + clock;
    return "SAVED " + new java.text.SimpleDateFormat("MMM d, h:mm a", java.util.Locale.US).format(new java.util.Date(t * 1000L));
  }
  // Waits (on the UI thread, without blocking) for the game thread to finish a quick save/load request.
  void qsAwait(long deadline, java.util.function.IntConsumer done) {
    int r; try { r = nativeQuickResult(); } catch (Throwable t) { r = -2; }
    if (r != 0 || android.os.SystemClock.uptimeMillis() > deadline) { done.accept(r); return; }
    final int[] dummy = {0}; getWindow().getDecorView().postDelayed(() -> qsAwait(deadline, done), 30);
  }
  void buildQuickSaveRows(LinearLayout list, float d, Runnable closeMenu) {
    long t; try { t = nativeQuickSaveTime(); } catch (Throwable e) { t = -1; }
    pdaSection(list, d, "QUICK SAVE  ·  SAVE ANYWHERE, LOAD BACK INSTANTLY  ·  YOUR MEMORY CARD SAVE IS NOT TOUCHED");
    if (t < 0) {
      TextView n = new TextView(this); n.setText("Load a save file first — quick saves belong to the save file you're playing."); n.setTextColor(0xFF94A3B8); n.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); n.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); n.setPadding(Math.round(4f*d), Math.round(8f*d), 0, 0); list.addView(n);
      return;
    }
    final TextView[] loadTv = {null}; final long[] armedUntil = {0L};
    final TextView[] saveTv = {null};
    saveTv[0] = pdaActionRow(list, d, "◉  Quick Save", "A = SAVE HERE", true, () -> {
      saveTv[0].setText("SAVING…"); saveTv[0].setTextColor(0xFF7DD3FC);
      try { nativeQuickRequest(1); } catch (Throwable e) {}
      qsAwait(android.os.SystemClock.uptimeMillis() + 1500, r -> {
        if (r == 1) { saveTv[0].setText("✓ SAVED"); saveTv[0].setTextColor(0xFF4ADE80); long nt; try { nt = nativeQuickSaveTime(); } catch (Throwable e) { nt = 0; } loadTv[0].setText(qsWhen(nt)); }
        else if (r == -1) { saveTv[0].setText("CAN'T SAVE HERE — STAND ON SOLID GROUND"); saveTv[0].setTextColor(0xFFF87171); }
        else { saveTv[0].setText("SAVE FAILED"); saveTv[0].setTextColor(0xFFF87171); }
        saveTv[0].postDelayed(() -> { saveTv[0].setText("A = SAVE HERE"); saveTv[0].setTextColor(0xFFFACC15); }, 2500);
      });
    });
    loadTv[0] = pdaActionRow(list, d, "↺  Quick Load", qsWhen(t), false, () -> {
      long now = android.os.SystemClock.uptimeMillis();
      long have; try { have = nativeQuickSaveTime(); } catch (Throwable e) { have = 0; }
      if (have <= 0) { loadTv[0].setText("NOTHING SAVED YET"); loadTv[0].setTextColor(0xFFF87171); loadTv[0].postDelayed(() -> { loadTv[0].setText(qsWhen(0)); loadTv[0].setTextColor(0xFFFACC15); }, 2000); return; }
      if (now > armedUntil[0]) {  // first press arms, second press within 3 s loads
        armedUntil[0] = now + 3000; loadTv[0].setText("PRESS A AGAIN TO LOAD — UNSAVED PROGRESS IS LOST"); loadTv[0].setTextColor(0xFFFB923C);
        loadTv[0].postDelayed(() -> { if (android.os.SystemClock.uptimeMillis() >= armedUntil[0]) { long h2; try { h2 = nativeQuickSaveTime(); } catch (Throwable e) { h2 = 0; } loadTv[0].setText(qsWhen(h2)); loadTv[0].setTextColor(0xFFFACC15); } }, 3050);
        return;
      }
      armedUntil[0] = 0; loadTv[0].setText("LOADING…"); loadTv[0].setTextColor(0xFF7DD3FC);
      try { nativeQuickRequest(2); } catch (Throwable e) {}
      qsAwait(now + 1500, r -> {
        if (r == 1) closeMenu.run();
        else { loadTv[0].setText(r == -1 ? "CAN'T LOAD RIGHT NOW" : "QUICK SAVE IS DAMAGED"); loadTv[0].setTextColor(0xFFF87171); }
      });
    });
    TextView tip = new TextView(this); tip.setText("Each save file has its own quick save. Quick saving works when you're on foot (not swimming, climbing or in a cutscene)."); tip.setTextColor(0xFF64748B); tip.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 9.5f); tip.setPadding(Math.round(4f*d), Math.round(6f*d), 0, 0); list.addView(tip);
  }
  void buildGyroRows(LinearLayout list, float d, boolean focusFirst) {
    final SharedPreferences p = gfxPrefs(); final String[] off = {"Off", "On"};
    pdaSection(list, d, "VIBRATION");
    gfxRow(list, d, "Vibration Strength", RUMBLE_NAMES, new int[]{Math.max(0, Math.min(3, p.getInt("rumble_lvl", 3)))}, v -> { p.edit().putInt("rumble_lvl", v).apply(); try { nativeSetRumble(RUMBLE_PCT[v]); } catch (Throwable ignored) {} }, focusFirst);
    pdaSection(list, d, "GYRO AIMING  \u00B7  TAP L TO RE-CENTER, HOLD L TO PAUSE");
    gfxRow(list, d, "Gyro Aiming", off, new int[]{gyroOn ? 1 : 0}, v -> { gyroOn = v == 1; p.edit().putBoolean("gyro_on", gyroOn).apply(); applyGyro(); }, false);
    gfxRow(list, d, "Gyro Sensitivity", GYRO_SENS_NAMES, new int[]{gyroSens}, v -> { gyroSens = v; p.edit().putInt("gyro_sens", v).apply(); applyGyro(); }, false);
    gfxRow(list, d, "Gyro Invert Y", off, new int[]{gyroInvY ? 1 : 0}, v -> { gyroInvY = v == 1; p.edit().putBoolean("gyro_inv_y", gyroInvY).apply(); }, false);
    gfxRow(list, d, "Gyro Invert X", off, new int[]{gyroInvX ? 1 : 0}, v -> { gyroInvX = v == 1; p.edit().putBoolean("gyro_inv_x", gyroInvX).apply(); }, false);
  }
  // Filter 2 is laid over Filter 1. Saved as the filter's id.
  void applyFilter2() { SharedPreferences p = gfxPrefs(); try { nativeSetFilter2(p.getInt("screen_filter2", 0), Math.max(1, Math.min(20, p.getInt("filter2_pct", 70) / 5)) * 5); } catch (Throwable ignored) {} }
  // In-game FILTERS tab: two slots, each a filter and how strongly it is mixed in. Filter 2 is applied to Filter 1's
  // finished picture. Each list leaves out the filter the other slot holds, so the same one can't be set twice.
  void buildFilterRows(LinearLayout list, float d) {
    final SharedPreferences p = gfxPrefs(); final int n = PhotoMode.FILTER_CHOICES.length;
    final int id1 = Math.max(0, Math.min(n - 1, p.getInt("screen_filter", 0)));
    int saved2 = Math.max(0, Math.min(n - 1, p.getInt("screen_filter2", 0))); if (saved2 == id1 && saved2 != 0) { saved2 = 0; p.edit().putInt("screen_filter2", 0).apply(); applyFilter2(); }
    final int id2 = saved2;
    final java.util.ArrayList<String> names1 = new java.util.ArrayList<>(), names2 = new java.util.ArrayList<>(); final java.util.ArrayList<Integer> ids1 = new java.util.ArrayList<>(), ids2 = new java.util.ArrayList<>();
    for (int i = 0; i < n; i++) { if (i == 0 || i != id2) { names1.add(PhotoMode.FILTER_CHOICES[i]); ids1.add(i); } if (i == 0 || i != id1) { names2.add(PhotoMode.FILTER_CHOICES[i]); ids2.add(i); } }
    final Runnable redo = () -> list.post(() -> { list.removeAllViews(); buildFilterRows(list, d); pdaGridify(list, d); });  // the other list changes
    TextView hd = new TextView(this); hd.setText("CHANGES APPLY INSTANTLY  \u00B7  MIX ANY TWO FILTERS, EACH AT ITS OWN STRENGTH"); hd.setTextColor(0xFF7DD3FC); hd.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); hd.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); hd.setPadding(0, 0, 0, Math.round(6f*d)); list.addView(hd);
    pdaSection(list, d, "FILTER 1");
    gfxRow(list, d, "Filter 1", names1.toArray(new String[0]), new int[]{Math.max(0, ids1.indexOf(id1))}, v -> { p.edit().putInt("screen_filter", ids1.get(v)).apply(); try { nativeSetScreenFilter(ids1.get(v)); } catch (Throwable ignored) {} redo.run(); }, false);
    gfxRow(list, d, "Filter 1 Strength", PhotoMode.STRENGTH_NAMES, new int[]{PhotoMode.strengthPct(p) / 5 - 1}, v -> { p.edit().putInt("filter_pct", (v + 1) * 5).apply(); try { nativeSetFilterStrength((v + 1) * 5); } catch (Throwable ignored) {} }, false);
    pdaSection(list, d, "FILTER 2  \u00B7  APPLIED ON TOP OF FILTER 1");
    gfxRow(list, d, "Filter 2", names2.toArray(new String[0]), new int[]{Math.max(0, ids2.indexOf(id2))}, v -> { p.edit().putInt("screen_filter2", ids2.get(v)).apply(); applyFilter2(); redo.run(); }, false);
    gfxRow(list, d, "Filter 2 Strength", PhotoMode.STRENGTH_NAMES, new int[]{Math.max(1, Math.min(20, p.getInt("filter2_pct", 70) / 5)) - 1}, v -> { p.edit().putInt("filter2_pct", (v + 1) * 5).apply(); applyFilter2(); }, false);
    TextView ph = new TextView(this); ph.setText("ORDER MATTERS: FILTER 2 WORKS ON FILTER 1'S PICTURE.   TRY  TOON + CRT  \u00B7  CLARITY + CINEMATIC  \u00B7  PIXEL + HANDHELD  \u00B7  GLOW + VHS.\nPHOTO MODE CYCLES FILTER 1 AND KEEPS FILTER 2."); ph.setTextColor(0xFF64748B); ph.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ph.setTextSize(TypedValue.COMPLEX_UNIT_SP, 8.5f); ph.setPadding(Math.round(4f*d), Math.round(8f*d), 0, Math.round(8f*d)); list.addView(ph);
  }
  void buildGfxRows(LinearLayout list, float d) {
    final SharedPreferences p = gfxPrefs(); final String[] off = {"Off", "On"};
    TextView hd = new TextView(this); hd.setText(String.format("CHANGES APPLY INSTANTLY  \u00B7  AUTO = %.2fx ON THIS SCREEN", autoScale)); hd.setTextColor(0xFF7DD3FC); hd.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); hd.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); hd.setPadding(0, 0, 0, Math.round(6f*d)); list.addView(hd);
    final String[] scaleNames = GFX_SCALE_NAMES.clone(); scaleNames[0] = String.format("Auto (%.2fx)", autoScale);
    // One-tap presets: {scale index, FSR mode, aniso index, heat guard}. Touching any of those four rows makes it Custom.
    final String[] presetNames = {"Custom", "Battery Saver", "Balanced", "Max Quality"};
    final int[][] presetVals = {null, {4, 4, 2, 1}, {0, 2, 1, 1}, {0, 0, 0, 0}};
    final int[] presetCur = {Math.max(0, Math.min(3, p.getInt("gfx_preset", 0)))}; final TextView[] presetTv = {null};
    final Runnable toCustom = () -> { if (presetCur[0] != 0) { presetCur[0] = 0; p.edit().putInt("gfx_preset", 0).apply(); if (presetTv[0] != null) presetTv[0].setText(presetNames[0] + " ▾"); } };
    pdaSection(list, d, "PERFORMANCE");
    presetTv[0] = gfxRow(list, d, "Performance Preset", presetNames, presetCur, v -> {
      p.edit().putInt("gfx_preset", v).apply(); if (v == 0) return;
      int[] pv = presetVals[v];
      p.edit().putInt("o0", pv[0]).putBoolean("o0_auto", true).putInt("fsr_mode", pv[1]).putInt("o3", pv[2]).putBoolean("heat_guard", pv[3] == 1).apply();
      applyLiveScale();
      try { nativeSetAniso(java.lang.reflect.Array.getInt(GFX_ANISO, pv[2])); } catch (Throwable ignored) {}
      try { nativeSetHeatGuard(pv[3]); } catch (Throwable ignored) {}
      list.post(() -> { list.removeAllViews(); buildGfxRows(list, d); pdaGridify(list, d); });  // show the new values
    }, true);
    ((View) presetTv[0].getParent()).setTag("full");
    TextView ph = new TextView(this); ph.setText("SAVER = 2x + FSR PERF  \u00B7  BALANCED = AUTO + FSR QUALITY  \u00B7  MAX = AUTO, NO FSR"); ph.setTextColor(0xFF64748B); ph.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ph.setTextSize(TypedValue.COMPLEX_UNIT_SP, 8.5f); ph.setPadding(Math.round(4f*d), 0, 0, Math.round(8f*d)); list.addView(ph);
    pdaSection(list, d, "DISPLAY");
    final String[] fpsNames = java.util.Arrays.copyOf(new String[]{"60 FPS", "90 FPS", "120 FPS"}, fpsChoices());
    if (fpsNames.length > 1) gfxRow(list, d, "Frame Rate", fpsNames, new int[]{Math.max(0, Math.min(fpsNames.length - 1, p.getInt("fps_mode", 0)))}, v -> { p.edit().putInt("fps_mode", v).apply(); applyFrameRate(); }, false);
    gfxRow(list, d, "Resolution Scale", scaleNames, new int[]{Math.max(0, Math.min(6, p.getInt("o0", 0)))}, v -> { toCustom.run(); p.edit().putInt("o0", v).putBoolean("o0_auto", true).apply(); applyLiveScale(); }, false);
    gfxRow(list, d, "Aspect Ratio", new String[]{"16:9", "20:9", "4:3"}, new int[]{Math.max(0, Math.min(2, p.getInt("o1", 2)))}, v -> { p.edit().putInt("o1", v).apply(); isNarrow = v == 2; try { nativeSetScreenStyle(v); } catch (Throwable t) {} final View dv = getWindow().getDecorView(); dv.post(() -> { applyNarrowSurface(dv); dv.requestLayout(); }); }, false);
    gfxRow(list, d, "FSR Upscaling", GFX_FSR_NAMES, new int[]{Math.max(0, Math.min(4, p.getInt("fsr_mode", 0)))}, v -> { toCustom.run(); p.edit().putInt("fsr_mode", v).apply(); applyLiveScale(); }, false);
    // Lite costs the same as no upscaler; Edge-Adaptive (SGSR) is ~20% more GPU on an SD855 for a little more edge detail.
    gfxRow(list, d, "Upscaler Sharpening", new String[]{"Lite (Fast)", "Edge-Adaptive"}, new int[]{p.getInt("fsr_sharp", 0) == 1 ? 1 : 0}, v -> { p.edit().putInt("fsr_sharp", v).apply(); applyLiveScale(); }, false);
    gfxRow(list, d, "Anisotropic Filtering", GFX_ANISO_NAMES, new int[]{Math.max(0, Math.min(4, p.getInt("o3", 0)))}, v -> { toCustom.run(); p.edit().putInt("o3", v).apply(); try { nativeSetAniso(java.lang.reflect.Array.getInt(GFX_ANISO, v)); } catch (Throwable ignored) {} }, false);
    gfxRow(list, d, "Heat Guard", off, new int[]{p.getBoolean("heat_guard", false) ? 1 : 0}, v -> { toCustom.run(); p.edit().putBoolean("heat_guard", v == 1).apply(); try { nativeSetHeatGuard(v); } catch (Throwable ignored) {} }, false);
    pdaSection(list, d, "ENHANCEMENTS");
    final File modDir = amUserDir != null ? new File(amUserDir) : null;
    if (!getPackageName().endsWith(".remaster"))
      gfxRow(list, d, "HD Textures", off, new int[]{p.getBoolean("t0", false) ? 1 : 0}, v -> { p.edit().putBoolean("t0", v == 1).apply(); try { nativeSetHdTextures(v); } catch (Throwable ignored) {} }, false);
    // The player's own texture pack, imported in the launcher (MODS tab). Only shown once one is installed.
    if (amUserDir != null && new File(amUserDir, "mods/zz.custom-textures/mod.json").exists())
      gfxRow(list, d, "Custom Texture Pack", off, new int[]{p.getBoolean("custom_tex_on", true) ? 1 : 0}, v -> { p.edit().putBoolean("custom_tex_on", v == 1).apply(); try { nativeSetCustomTextures(v); } catch (Throwable ignored) {} }, false);
    final int gpuTier = getIntent() != null ? getIntent().getIntExtra("FOXHOLLOW_REFL_TIER", 0) : 0;
    final boolean reflHeavy = reflectionsHeavy(gpuTier);
    final int[] reflCur = {p.getBoolean("t1", false) ? 1 : 0}; final TextView[] reflTv = {null};
    reflTv[0] = gfxRow(list, d, "Water Reflections", off, reflCur, v -> {
      p.edit().putBoolean("t1", v == 1).apply(); writeModConfig(modDir, REFL_MOD, "enabled", v == 1);
      if (v == 1 && reflHeavy) list.postDelayed(() -> {  // after the A key-up, or it lands on the dialog's button
        pdaConfirm(this, list, reflWarnTitle(gpuTier), reflWarnText(gpuTier), "Turn On Anyway", "Cancel", null,
          () -> { reflCur[0] = 0; if (reflTv[0] != null) reflTv[0].setText("Off"); p.edit().putBoolean("t1", false).apply(); writeModConfig(modDir, REFL_MOD, "enabled", false); });
      }, 400);
    }, false);
    gfxRow(list, d, "Reflection Quality", REFL_Q_NAMES, new int[]{Math.max(0, Math.min(2, p.getInt("refl_q", 2)))}, v -> { p.edit().putInt("refl_q", v).apply(); writeModConfig(modDir, REFL_MOD, "quality", REFL_Q_IDS[v]); }, false);
    String[] strLabels = {"Floor Reflections", "Water Reflection Strength", "Ice Reflections"};
    for (int w = 0; w < 3; w++) { final int which = w;
      gfxRow(list, d, strLabels[w], REFL_STR_NAMES, new int[]{Math.max(0, Math.min(REFL_STR_NAMES.length - 1, p.getInt(REFL_STR_PREFS[w], 0)))}, v -> { p.edit().putInt(REFL_STR_PREFS[which], v).apply(); writeModConfig(modDir, REFL_MOD, REFL_STR_KEYS[which], reflStrength(which, v)); }, false); }
    if (reflHeavy) {
      TextView rw = new TextView(this); rw.setText(gpuTier >= 3 ? "\u26A0 REFLECTIONS ARE HEAVY ON THIS DEVICE: LOWER FPS, MORE HEAT (NO FAN)" : "\u26A0 REFLECTIONS NEED A SNAPDRAGON 8 ELITE-SERIES CHIP: CAN'T HOLD 60 FPS HERE");
      rw.setTextColor(0xFFF59E0B); rw.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); rw.setTextSize(TypedValue.COMPLEX_UNIT_SP, 8.5f);
      rw.setPadding(Math.round(4f*d), Math.round(2f*d), 0, Math.round(6f*d)); list.addView(rw);
    }
    pdaSection(list, d, "OVERLAY");
    gfxRow(list, d, "FPS Counter", off, new int[]{sFps ? 1 : 0}, v -> { sFps = v == 1; p.edit().putBoolean("t3", sFps).apply(); ensureHud(); }, false);
    gfxRow(list, d, "Frame Time", off, new int[]{sFt ? 1 : 0}, v -> { sFt = v == 1; p.edit().putBoolean("t6", sFt).apply(); ensureHud(); }, false);
    gfxRow(list, d, "GPU Load & Clock", off, new int[]{sGpu ? 1 : 0}, v -> { sGpu = v == 1; p.edit().putBoolean("show_gpu", sGpu).apply(); if (sGpu) new Thread(this::readGpuStats).start(); ensureHud(); }, false);
    gfxRow(list, d, "CPU Clock", off, new int[]{sCpu ? 1 : 0}, v -> { sCpu = v == 1; p.edit().putBoolean("t9", sCpu).apply(); ensureHud(); }, false);
    gfxRow(list, d, "Temperature", off, new int[]{sTemp ? 1 : 0}, v -> { sTemp = v == 1; p.edit().putBoolean("t4", sTemp).apply(); ensureHud(); }, false);
    gfxRow(list, d, "RAM Usage", off, new int[]{sRam ? 1 : 0}, v -> { sRam = v == 1; p.edit().putBoolean("t8", sRam).apply(); ensureHud(); }, false);
    gfxRow(list, d, "Battery", off, new int[]{sBat ? 1 : 0}, v -> { sBat = v == 1; p.edit().putBoolean("t7", sBat).apply(); ensureHud(); }, false);
    gfxRow(list, d, "Time Left", off, new int[]{sBatLeft ? 1 : 0}, v -> { sBatLeft = v == 1; p.edit().putBoolean("show_batleft", sBatLeft).apply(); ensureHud(); }, false);
    gfxRow(list, d, "Position", new String[]{"Top-Left", "Top-Right", "Bottom-Left", "Bottom-Right"}, new int[]{Math.max(0, Math.min(3, hudPos))}, v -> { hudPos = v; p.edit().putInt("o6", v).apply(); applyHudLayout(); }, false);
    gfxRow(list, d, "Size", new String[]{"Compact", "Medium", "Large"}, new int[]{Math.max(0, Math.min(2, hudSize))}, v -> { hudSize = v; p.edit().putInt("o7", v).apply(); applyHudLayout(); }, false);
  }

  void setupHudOverlay() {
    float d = getResources().getDisplayMetrics().density;
    hudView = new TextView(this); hudView.setTextColor(0xFFF8FAFC); hudView.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
    hudView.setIncludeFontPadding(false); hudView.setTextSize(TypedValue.COMPLEX_UNIT_SP, hudSize == 0 ? 9.5f : (hudSize == 2 ? 13f : 11f));
    GradientDrawable bg = new GradientDrawable(); bg.setColor(0x78060A12); bg.setCornerRadius(9f * d);
    hudView.setBackground(bg); hudView.setPadding(Math.round(8f * d), Math.round(3f * d), Math.round(8f * d), Math.round(3f * d));
    int grav = hudPos == 1 ? (Gravity.TOP | Gravity.END) : hudPos == 2 ? (Gravity.BOTTOM | Gravity.START) : hudPos == 3 ? (Gravity.BOTTOM | Gravity.END) : (Gravity.TOP | Gravity.START);
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, grav); lp.setMargins(Math.round(4f * d), Math.round(3f * d), Math.round(4f * d), Math.round(3f * d)); addContentView(hudView, lp);
    Thread statBg = new Thread(() -> { while (!isFinishing()) { try { if (sCpu) cachedKhz = readMaxCpuKhz(); if (sGpu) readGpuStats(); if (sTemp) cachedTemp = readTempC(); if (sBat || sBatLeft) cachedBat = readBatteryStr(); if (sRam) cachedRamKb = readGameRamKb(); Thread.sleep((sBat || sBatLeft) && batSamples < 16 ? 250 : 1000); } catch (Throwable ignored) {} } }); statBg.setDaemon(true); statBg.start();
    // Dev-only: pocket-hollow/debug_knobs.txt (key=value lines) lets adb change render settings without menu taps.
    Thread knobs = new Thread(() -> { String last = ""; while (!isFinishing()) { try { Thread.sleep(1000); if (amUserDir == null) continue; File kf = new File(amUserDir, "debug_knobs.txt"); if (!kf.exists()) continue;
      String txt = new String(java.nio.file.Files.readAllBytes(kf.toPath())).trim(); if (txt.equals(last)) continue; last = txt;
      for (String ln : txt.split("\\s+")) { String[] kv = ln.split("="); if (kv.length != 2) continue; final String k = kv[0]; final String v = kv[1];
        runOnUiThread(() -> { try { switch (k) { case "scale": nativeSetRenderScale(Float.parseFloat(v)); break; case "upscaler": nativeSetUpscaler(Integer.parseInt(v)); break;
          case "aniso": nativeSetAniso(Integer.parseInt(v)); break; case "hd": nativeSetHdTextures(Integer.parseInt(v)); break; case "heat": nativeSetHeatGuard(Integer.parseInt(v)); break; }
          android.util.Log.i("fhknobs", k + "=" + v); } catch (Throwable ignored) {} }); } } catch (Throwable ignored) {} } }); knobs.setDaemon(true); knobs.start(); hudHandler = new Handler(Looper.getMainLooper());
    hudHandler.post(new Runnable() { @Override public void run() {
      try { long st = nativeGetFrameStats(); int f = (int)(st >>> 32); int us = (int)(st & 0xFFFFFFFFL); long now = System.nanoTime(); if (lastNativeFrames >= 0 && lastStatNs > 0) { float dt = (now - lastStatNs) / 1000000000f; if (dt > 0.05f) curFps = Math.max(0f, (f - lastNativeFrames) / dt); } lastNativeFrames = f; lastStatNs = now; if (us > 0) curMs = us / 1000f; else if (curFps > 0.5f) curMs = 1000f / curFps; if (!bootCleared && f > 30) { bootCleared = true; String cd = getIntent().getStringExtra("FOXHOLLOW_CACHE_DIR"); if (cd != null) new File(cd, "boot_guard.flag").delete(); } } catch (Throwable ignored) {}
      if (hudView != null) { hudView.setText(buildTelemetryPill()); hudHandler.postDelayed(this, 500); }
    } });
  }
  void addSeg(SpannableStringBuilder sb, String lbl, String val, int valCol) {
    if (sb.length() > 0) { int s0 = sb.length(); sb.append("  \u2022  "); sb.setSpan(new ForegroundColorSpan(0xFF475569), s0, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE); }
    if (!lbl.isEmpty()) { int s1 = sb.length(); sb.append(lbl).append(" "); sb.setSpan(new ForegroundColorSpan(0xFF94A3B8), s1, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE); }
    int s2 = sb.length(); sb.append(val); sb.setSpan(new ForegroundColorSpan(valCol), s2, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
  }
  CharSequence buildTelemetryPill() {
    SpannableStringBuilder sb = new SpannableStringBuilder();
    if (sFps) addSeg(sb, "FPS", String.format("%.0f", curFps), curFps >= 55f ? 0xFF34D399 : (curFps >= 40f ? 0xFFFBBF24 : 0xFFF87171));
    if (sFt) addSeg(sb, "", String.format("%.1f ms", curMs), 0xFFE2E8F0);
    if (sCpu) { long khz = cachedKhz; if (khz > 0) addSeg(sb, "CPU", String.format("%.2f GHz", khz / 1000000f), 0xFF93C5FD); }
    if (sGpu) { int gb = cachedGpuBusy, gm = cachedGpuMhz; if (gb >= 0) addSeg(sb, "GPU", gm > 0 ? String.format("%d%% %dMHz", gb, gm) : String.format("%d%%", gb), gb >= 90 ? 0xFFF87171 : (gb >= 70 ? 0xFFFBBF24 : 0xFFC4B5FD)); }
    if (sTemp) { float tc = cachedTemp; if (tc > 0f) addSeg(sb, "", String.format("%.1f\u00B0C", tc), tc >= 75f ? 0xFFF87171 : 0xFFFDE68A); }
    if (sRam) { long kb = cachedRamKb; if (kb > 0) addSeg(sb, "RAM", kb >= 1048576L ? String.format("%.2fG", kb / 1048576f) : String.format("%dM", kb / 1024L), 0xFFCBD5E1); }
    if (sBat && cachedBat != null) { addSeg(sb, "BAT", cachedBat, 0xFF67E8F9); }
    if (sBatLeft && cachedBatLeft != null) { addSeg(sb, "LEFT", cachedBatLeft, 0xFF86EFAC); }
    return sb;
  }
  @Override public void onWindowFocusChanged(boolean hasFocus) { super.onWindowFocusChanged(hasFocus); if (hasFocus) { applyGameEdgeToEdge20x9(); applyNarrowSurface(getWindow().getDecorView()); } }
  @Override protected void onDestroy() { super.onDestroy(); System.exit(0); }
  long cachedGfxKb = 0L; int gfxTick = 0;
  long readGameRamKb() {
    long rssKb = 0L;
    try (BufferedReader br = new BufferedReader(new FileReader("/proc/self/status"))) {
      String line;
      while ((line = br.readLine()) != null) {
        if (line.startsWith("VmRSS:")) {
          String digits = line.replaceAll("[^0-9]", "");
          if (!digits.isEmpty()) { rssKb = Long.parseLong(digits); break; }
        }
      }
    } catch (Throwable ignored) {}
    if ((gfxTick++ % 4) == 0) {
      try {
        android.os.Debug.MemoryInfo dmi = new android.os.Debug.MemoryInfo();
        android.os.Debug.getMemoryInfo(dmi);
        String g = dmi.getMemoryStat("summary.graphics");
        if (g != null && !g.isEmpty()) cachedGfxKb = Long.parseLong(g);
      } catch (Throwable ignored) {}
    }
    return rssKb + cachedGfxKb;
  }

  // Battery: percent, power draw, and time left at the current drain (charge counter / smoothed current), unplugged only.
  double batAvgUa = -1; int batSamples = 0; boolean batWasCharging = false;
  String readBatteryStr() { try {
    BatteryManager bm = (BatteryManager) getSystemService(BATTERY_SERVICE);
    int pct = bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
    int ua = Math.abs(bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CURRENT_NOW));
    if (ua > 0 && ua < 1000) ua *= 1000;  // some devices report mA
    boolean charging = Build.VERSION.SDK_INT >= 23 && bm.isCharging();
    if (charging != batWasCharging) { batWasCharging = charging; batSamples = 0; batAvgUa = -1; }  // plug/unplug restarts the warm-up
    if (ua > 1000) {
      batSamples++;
      if (batSamples <= 16) batAvgUa = batAvgUa < 0 ? ua : batAvgUa + (ua - batAvgUa) / batSamples;  // warm-up: true mean, 4 Hz
      else batAvgUa = batAvgUa * 0.85 + ua * 0.15;                                                    // then light smoothing, 1 Hz
    }
    String w = ua > 1000 ? String.format(" (%.1fW)", (ua / 1000000f) * 3.85f) : "";
    String left = "";
    long uah = bm.getLongProperty(BatteryManager.BATTERY_PROPERTY_CHARGE_COUNTER);
    if (!charging && uah > 0 && batAvgUa > 20000 && batSamples >= 2) {
      long mins = Math.round(uah / batAvgUa * 60.0);
      if (mins > 0 && mins < 48 * 60) left = mins >= 60 ? String.format(" ~%dh", Math.round(mins / 60.0)) : String.format(" ~%dm", mins);
    } else if (charging) left = " ⚡";
    cachedBatLeft = left.isEmpty() ? null : left.trim();
    return pct + "%" + w;
  } catch (Throwable ignored) { return null; } }
  long readMaxCpuKhz() { long best = 0; for (int c = 0; c < 8; c++) { try (BufferedReader br = new BufferedReader(new FileReader("/sys/devices/system/cpu/cpu" + c + "/cpufreq/scaling_cur_freq"))) { long v = Long.parseLong(br.readLine().trim()); if (v > best) best = v; } catch (Throwable ignored) {} } return best; }
  float readTempC() { for (int z = 0; z < 16; z++) { try (BufferedReader br = new BufferedReader(new FileReader("/sys/class/thermal/thermal_zone" + z + "/temp"))) { float v = Float.parseFloat(br.readLine().trim()); if (v > 1000f) v /= 1000f; if (v >= 20f && v <= 115f) return v; } catch (Throwable ignored) {} } Intent bi = registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED)); return bi != null ? bi.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0) / 10f : 0f; }

  void applyNarrowSurface(View v) {
    if (v instanceof SurfaceView) {
      android.util.DisplayMetrics dm = getResources().getDisplayMetrics();
      int sw = dm.widthPixels, sh = dm.heightPixels;
      if (Build.VERSION.SDK_INT >= 30) { android.graphics.Rect rb = getWindowManager().getMaximumWindowMetrics().getBounds(); if (rb.width() > 0 && rb.height() > 0) { sw = rb.width(); sh = rb.height(); } }
      int fullW = Math.max(sw, sh), fullH = Math.min(sw, sh);
      int w43 = isNarrow ? Math.min(fullW, Math.round(fullH * 4f / 3f)) : ViewGroup.LayoutParams.MATCH_PARENT;
      ViewGroup.LayoutParams lp = v.getLayoutParams();
      if (lp != null && (lp.width != w43 || lp.height != ViewGroup.LayoutParams.MATCH_PARENT)) {
        lp.width = w43; lp.height = ViewGroup.LayoutParams.MATCH_PARENT;
        if (lp instanceof FrameLayout.LayoutParams) ((FrameLayout.LayoutParams) lp).gravity = Gravity.CENTER_HORIZONTAL;
        else if (lp instanceof RelativeLayout.LayoutParams) ((RelativeLayout.LayoutParams) lp).addRule(RelativeLayout.CENTER_IN_PARENT, RelativeLayout.TRUE);
        v.setLayoutParams(lp);
      }
      return;
    }
    if (v instanceof ViewGroup) { ViewGroup vg = (ViewGroup) v; for (int idx = 0; idx < vg.getChildCount(); idx++) applyNarrowSurface(vg.getChildAt(idx)); }
  }

  
  void setupTouchOverlay() {
    float d = getResources().getDisplayMetrics().density; FrameLayout root = findViewById(android.R.id.content); if (root == null) return;
    touchView = new GcTouchView(this, getSharedPreferences("fh_touch_cfg", MODE_PRIVATE), touchHaptics, touchScale); touchView.setVisibility(touchEnabled ? View.VISIBLE : View.GONE); root.addView(touchView, new FrameLayout.LayoutParams(-1, -1));
    touchBar = new LinearLayout(this); touchBar.setOrientation(LinearLayout.HORIZONTAL); touchPill = mkP(d); alphaPill = mkP(d); editPill = mkP(d); resetPill = mkP(d);
    LinearLayout.LayoutParams g = new LinearLayout.LayoutParams(-2, -2); g.leftMargin = Math.round(6f*d); touchBar.addView(touchPill); touchBar.addView(alphaPill, g); touchBar.addView(editPill, g); touchBar.addView(resetPill, g);
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.CENTER_HORIZONTAL); lp.topMargin = Math.round(8f*d); // top bar removed
    touchPill.setOnClickListener(v -> setTouchVis(touchView.getVisibility() != View.VISIBLE));
    alphaPill.setOnClickListener(v -> { touchView.cycleAlpha(); refreshTopBar(); });
    editPill.setOnClickListener(v -> { touchView.editMode = !touchView.editMode; if (!touchView.editMode) touchView.saveLayout(); touchView.invalidate(); refreshTopBar(); }); resetPill.setOnClickListener(v -> { touchView.resetLayoutToDefault(); refreshTopBar(); });
    refreshTopBar();
  }
  TextView mkP(float d) { TextView t = new TextView(this); t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 9.5f); t.setTypeface(Typeface.DEFAULT_BOLD); t.setPadding(Math.round(9f*d), Math.round(3f*d), Math.round(9f*d), Math.round(3f*d)); return t; }
  void stP(TextView t, String x, int fg, int st, float d) { if (t==null) return; t.setText(x); t.setTextColor(fg); GradientDrawable b = new GradientDrawable(); b.setColor(0x66080C14); b.setCornerRadius(99f*d); b.setStroke(Math.max(1,Math.round(d)), st); t.setBackground(b); }
  void refreshTopBar() { if (touchView==null) return; float d = getResources().getDisplayMetrics().density; boolean v = touchView.getVisibility()==View.VISIBLE; stP(touchPill, v?"PAD ON":"PAD", v?0xFF34D399:0xCC94A3B8, v?0x9934D399:0x4494A3B8, d); alphaPill.setVisibility(v?View.VISIBLE:View.GONE); editPill.setVisibility(v?View.VISIBLE:View.GONE); stP(alphaPill, Math.round(touchView.uiAlpha*100f)+"%", 0xFFE2E8F0, 0x5594A3B8, d); stP(editPill, touchView.editMode?"DONE":"EDIT", touchView.editMode?0xFFFACC15:0xCC94A3B8, touchView.editMode?0xAAFACC15:0x4494A3B8, d); resetPill.setVisibility((v && touchView.editMode)?View.VISIBLE:View.GONE); stP(resetPill, "RESET", 0xFFF87171, 0x99F87171, d); }
  void setTouchVis(boolean v) { if (aeBtn != null) aeBtn.setVisibility(v ? View.VISIBLE : View.GONE); if (touchView==null) return; touchView.editMode=false; touchView.setVisibility(v?View.VISIBLE:View.GONE); if (!v) { touchView.resetAll(); try { nativeSetTouchPad(0L); } catch (Throwable ignored) {} } refreshTopBar(); refreshMoonBtn(); }
  void setMoonBit(int bit, boolean on) { int m = on ? (moonMask | bit) : (moonMask & ~bit); if (m == moonMask) return; moonMask = m; try { nativeSetMoonHeld(m); } catch (Throwable ignored) {} }
  void refreshMoonBtn() { if (moonBtn == null) return; boolean vis = amethystMod && touchView != null && touchView.getVisibility() == View.VISIBLE && java.lang.reflect.Array.getInt(amVals, 18) != 0; moonBtn.setVisibility(vis ? View.VISIBLE : View.GONE); if (!vis) setMoonBit(2, false); }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
    if (photo != null && photo.key(e)) return true;
    int kc = e.getKeyCode();
    if (kc == KeyEvent.KEYCODE_BUTTON_L1 && (e.getAction() == KeyEvent.ACTION_DOWN || e.getAction() == KeyEvent.ACTION_UP)) { setMoonBit(1, e.getAction() == KeyEvent.ACTION_DOWN); } if (!amethystMod && (kc == KeyEvent.KEYCODE_BUTTON_THUMBL || kc == KeyEvent.KEYCODE_BUTTON_THUMBR)) { boolean gdn = (e.getAction() == KeyEvent.ACTION_DOWN); if (kc == KeyEvent.KEYCODE_BUTTON_THUMBL) l3Down = gdn; else r3Down = gdn; if (gdn && l3Down && r3Down && e.getRepeatCount() == 0) { l3Down = false; r3Down = false; showAmethystMenu(); return true; } } if (amethystMod && (kc == KeyEvent.KEYCODE_BUTTON_THUMBL || kc == KeyEvent.KEYCODE_BUTTON_THUMBR)) { boolean dn = (e.getAction() == KeyEvent.ACTION_DOWN); if (kc == KeyEvent.KEYCODE_BUTTON_THUMBL) l3Down = dn; else r3Down = dn; if (dn && pendingCMenuKey != 0 && kc != pendingCMenuKey) pendingCMenuKey = 0; if (dn && l3Down && r3Down && e.getRepeatCount() == 0) { l3Down = false; r3Down = false; lastR3ToggleMs = 0L; pendingCMenuKey = 0; showAmethystMenu(); return true; } } if (amethystMod) { int cact = e.getAction(); if (swallowUpKey != 0 && kc == swallowUpKey) { if (cact == KeyEvent.ACTION_UP) swallowUpKey = 0; return true; } if (cact == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0 && camKeyDown(kc)) { swallowUpKey = kc; return true; } if (cact == KeyEvent.ACTION_UP && kc == pendingCMenuKey) { pendingCMenuKey = 0; fireCMenu(); } }
    if (kc == KeyEvent.KEYCODE_BACK || (e.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD || (e.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK || (e.getSource() & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD) {
      if (touchEnabled && touchView != null && touchView.getVisibility() == View.VISIBLE) setTouchVis(false);
      if (physCustom) {
        int bit = 0; for (int k = 0; k < java.lang.reflect.Array.getLength(kcMap); k++) { if (java.lang.reflect.Array.getInt(kcMap, k) == kc) bit |= java.lang.reflect.Array.getInt(gcBits, k); }
        if (bit != 0) { if (e.getAction() == KeyEvent.ACTION_DOWN) physMask |= bit; else if (e.getAction() == KeyEvent.ACTION_UP) physMask &= ~bit; try { nativeSetPhysPad(physMask, 1); } catch (Throwable ignored) {} return true; }
      }
      if (kc == KeyEvent.KEYCODE_BACK) return true;
    }
    return super.dispatchKeyEvent(e);
  }
  @Override public boolean dispatchTouchEvent(MotionEvent ev) { if (touchEnabled && ev.getActionMasked() == MotionEvent.ACTION_DOWN && touchView != null && touchView.getVisibility() != View.VISIBLE) setTouchVis(true); return super.dispatchTouchEvent(ev); }
  @Override public boolean dispatchGenericMotionEvent(MotionEvent e) { if (photo != null && photo.motion(e)) return true; if ((e.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK&&(Math.abs(e.getAxisValue(MotionEvent.AXIS_X))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Y))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Z))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_RZ))>0.25f)) { if (cam360Btn != null) cam360Btn.setVisibility(View.GONE); if (aeBtn != null) aeBtn.setVisibility(View.GONE); if (touchView != null && touchView.getVisibility() == View.VISIBLE) setTouchVis(false); } return super.dispatchGenericMotionEvent(e); }
  static final class GcTouchView extends View {
    final float d; final android.content.SharedPreferences prefs;
    final Paint fp = new Paint(Paint.ANTI_ALIAS_FLAG), rp = new Paint(Paint.ANTI_ALIAS_FLAG), tp = new Paint(Paint.ANTI_ALIAS_FLAG), gp = new Paint(Paint.ANTI_ALIAS_FLAG);
    int lPtr = -1, cPtr = -1, dPtr = -1, lastBtns = 0, dragIdx = -1, selIdx = 3; Runnable onSel; final float[] itemSc = new float[]{1f,1f,1f,1f,1f,1f,1f,1f,1f,1f,1f}; boolean editMode = false, hapticsOn = true; float uiAlpha = 0.78f, scaleMul = 1f, dragOffX, dragOffY;
    float lBx, lBy, lCx, lCy, defLx, defLy, lR, cBx, cBy, cCx, cCy, defCx, defCy, cR, dpadX, dpadY, dpadR;
    final java.util.HashMap<Integer, Integer> pBtn = new java.util.HashMap<>();
    static final class Btn { final int m, col, kind; final String lbl; float cx, cy, r, w, h, ang; Btn(int m, String l, int c, int k, float a){this.m=m;lbl=l;col=c;kind=k;ang=a;} }
    final Btn[] bs = { new Btn(0x0100,"A",0xFF10B981,0,0f), new Btn(0x0200,"B",0xFFEF4444,0,0f), new Btn(0x0400,"X",0xFFCBD5E1,1,66f), new Btn(0x0800,"Y",0xFFCBD5E1,1,-24f), new Btn(0x0040,"L",0xFF94A3B8,2,0f), new Btn(0x0020,"R",0xFF94A3B8,2,0f), new Btn(0x0010,"Z",0xFF818CF8,2,0f), new Btn(0x1000,"START",0xFFCBD5E1,2,0f) };
    GcTouchView(Context c, android.content.SharedPreferences p, boolean hap, float sc) { super(c); prefs = p; hapticsOn = hap; scaleMul = sc; d = c.getResources().getDisplayMetrics().density; uiAlpha = p.getFloat("alpha", 0.78f); for(int k=0;k<11;k++) java.lang.reflect.Array.setFloat(itemSc,k,p.getFloat("sc_"+k,1f)); tp.setTextAlign(Paint.Align.CENTER); tp.setTypeface(Typeface.DEFAULT_BOLD); gp.setStyle(Paint.Style.STROKE); }
    void cycleAlpha() { uiAlpha = uiAlpha > 0.90f ? 0.35f : (uiAlpha < 0.45f ? 0.58f : (uiAlpha < 0.68f ? 0.78f : 1.0f)); prefs.edit().putFloat("alpha", uiAlpha).apply(); invalidate(); }
    void resetAll() { lPtr = cPtr = dPtr = -1; pBtn.clear(); lastBtns = 0; lCx = lBx = defLx; lCy = lBy = defLy; cCx = cBx = defCx; cCy = cBy = defCy; invalidate(); }
    Btn gb(int i) { return (Btn) java.lang.reflect.Array.get(bs, i); }
    @Override protected void onSizeChanged(int w, int h, int ow, int oh) {
      float s = scaleMul; lR = 54f*d*s*java.lang.reflect.Array.getFloat(itemSc,0); defLx = prefs.getFloat("lx", Math.max(lR+24f*d, w*0.125f)); defLy = prefs.getFloat("ly", h - Math.max(lR+28f*d, h*0.26f)); lBx = lCx = defLx; lBy = lCy = defLy;
      cR = 38f*d*s*java.lang.reflect.Array.getFloat(itemSc,1); defCx = prefs.getFloat("cx", w - Math.max(198f*d, w*0.245f)); defCy = prefs.getFloat("cy", h - Math.max(cR+22f*d, h*0.16f)); cBx = cCx = defCx; cBy = cCy = defCy;
      dpadR = 42f*d*s*java.lang.reflect.Array.getFloat(itemSc,2); dpadX = prefs.getFloat("dx", Math.max(176f*d, w*0.245f)); dpadY = prefs.getFloat("dy", h - Math.max(dpadR+18f*d, h*0.16f));
      float ax = prefs.getFloat("ax", w - Math.max(88f*d, w*0.115f)), ay = prefs.getFloat("ay", h - Math.max(98f*d, h*0.26f));
      Btn bA = gb(0); bA.cx = ax; bA.cy = ay; bA.r = 32f*d*s*java.lang.reflect.Array.getFloat(itemSc,3); Btn bB = gb(1); bB.cx = prefs.getFloat("bx", ax - 54f*d*s); bB.cy = prefs.getFloat("by", ay + 22f*d*s); bB.r = 22f*d*s*java.lang.reflect.Array.getFloat(itemSc,4);
      Btn bX = gb(2); bX.cx = prefs.getFloat("xx", ax + 48f*d*s); bX.cy = prefs.getFloat("xy", ay - 10f*d*s); float sx=java.lang.reflect.Array.getFloat(itemSc,5); bX.w = 48f*d*s*sx; bX.h = 26f*d*s*sx; Btn bY = gb(3); bY.cx = prefs.getFloat("yx", ax - 10f*d*s); bY.cy = prefs.getFloat("yy", ay - 48f*d*s); float sy=java.lang.reflect.Array.getFloat(itemSc,6); bY.w = 48f*d*s*sy; bY.h = 26f*d*s*sy;
      Btn bL = gb(4); bL.cx = prefs.getFloat("lx_b", 58f*d); bL.cy = prefs.getFloat("ly_b", 36f*d); float sl=java.lang.reflect.Array.getFloat(itemSc,7); bL.w = 82f*d*s*sl; bL.h = 34f*d*s*sl;
      Btn bR = gb(5); bR.cx = prefs.getFloat("rx_b", w - 58f*d); bR.cy = prefs.getFloat("ry_b", 56f*d); float sr=java.lang.reflect.Array.getFloat(itemSc,8); bR.w = 82f*d*s*sr; bR.h = 34f*d*s*sr;
      Btn bZ = gb(6); bZ.cx = prefs.getFloat("zx_b", w - 138f*d); bZ.cy = prefs.getFloat("zy_b", 56f*d); float sz=java.lang.reflect.Array.getFloat(itemSc,9); bZ.w = 58f*d*s*sz; bZ.h = 30f*d*s*sz;
      Btn bS = gb(7); bS.cx = prefs.getFloat("sx_b", w * 0.5f); bS.cy = prefs.getFloat("sy_b", h - 26f*d); float ss=java.lang.reflect.Array.getFloat(itemSc,10); bS.w = 74f*d*s*ss; bS.h = 26f*d*s*ss;
    }
    void setSelScale(float v){v=Math.max(0.40f,Math.min(2.50f,v));java.lang.reflect.Array.setFloat(itemSc,selIdx,v);onSizeChanged(getWidth(),getHeight(),getWidth(),getHeight());invalidate();} void adjScale(float dl){float v=Math.max(0.65f,Math.min(1.65f,java.lang.reflect.Array.getFloat(itemSc,selIdx)+dl));java.lang.reflect.Array.setFloat(itemSc,selIdx,v);onSizeChanged(getWidth(),getHeight(),getWidth(),getHeight());invalidate();} void resetLayoutToDefault() { for(int k=0;k<11;k++){java.lang.reflect.Array.setFloat(itemSc,k,1f);prefs.edit().remove("sc_"+k).apply();} prefs.edit().remove("lx").remove("ly").remove("cx").remove("cy").remove("dx").remove("dy").remove("ax").remove("ay").remove("bx").remove("by").remove("xx").remove("xy").remove("yx").remove("yy").remove("lx_b").remove("ly_b").remove("rx_b").remove("ry_b").remove("zx_b").remove("zy_b").remove("sx_b").remove("sy_b").apply(); onSizeChanged(getWidth(), getHeight(), getWidth(), getHeight()); invalidate(); } void saveLayout() { for(int k=0;k<11;k++) prefs.edit().putFloat("sc_"+k,java.lang.reflect.Array.getFloat(itemSc,k)).apply(); Btn bB=gb(1),bX=gb(2),bY=gb(3); prefs.edit().putFloat("bx",bB.cx).putFloat("by",bB.cy).putFloat("xx",bX.cx).putFloat("xy",bX.cy).putFloat("yx",bY.cx).putFloat("yy",bY.cy).apply();
      Btn bA = gb(0), bL = gb(4), bR = gb(5), bZ = gb(6), bS = gb(7);
      prefs.edit().putFloat("lx",defLx).putFloat("ly",defLy).putFloat("cx",defCx).putFloat("cy",defCy).putFloat("dx",dpadX).putFloat("dy",dpadY).putFloat("ax",bA.cx).putFloat("ay",bA.cy).putFloat("lx_b",bL.cx).putFloat("ly_b",bL.cy).putFloat("rx_b",bR.cx).putFloat("ry_b",bR.cy).putFloat("zx_b",bZ.cx).putFloat("zy_b",bZ.cy).putFloat("sx_b",bS.cx).putFloat("sy_b",bS.cy).apply();
    }
    int hitBtn(float x, float y) { int best = 0; float bd = 1e9f; for (int i = 0; i < 8; i++) { Btn b = gb(i); float rad = b.kind == 0 ? b.r * 1.22f : Math.max(b.w, b.h) * 0.60f; float dist = (float)Math.hypot(x-b.cx, y-b.cy); if (dist <= rad && dist < bd) { bd = dist; best = b.m; } } return best; }
    int dpadMask(float x, float y) { float dx = x - dpadX, dy = y - dpadY; if (Math.hypot(dx, dy) < dpadR * 0.22f) return 0; int m = 0; if (dx < -dpadR*0.28f) m |= 1; if (dx > dpadR*0.28f) m |= 2; if (dy > dpadR*0.28f) m |= 4; if (dy < -dpadR*0.28f) m |= 8; return m; }
    @Override public boolean onTouchEvent(MotionEvent e) {
      int a = e.getActionMasked(), i = e.getActionIndex(), id = e.getPointerId(i); float x = e.getX(i), y = e.getY(i); int w = getWidth(), h = getHeight();
      if (editMode) { if (a == MotionEvent.ACTION_DOWN) { Btn bA=gb(0),bB=gb(1),bX=gb(2),bY=gb(3),bL=gb(4),bR=gb(5),bZ=gb(6),bS=gb(7); float[] px={defLx,defCx,dpadX,bA.cx,bB.cx,bX.cx,bY.cx,bL.cx,bR.cx,bZ.cx,bS.cx}, py={defLy,defCy,dpadY,bA.cy,bB.cy,bX.cy,bY.cy,bL.cy,bR.cy,bZ.cy,bS.cy}; dragIdx=-1; float bd=64f*d; for(int k=0;k<11;k++){float dist=(float)Math.hypot(x-px[k],y-py[k]);if(dist<bd){bd=dist;dragIdx=k;selIdx=k;if(onSel!=null)onSel.run();dragOffX=px[k]-x;dragOffY=py[k]-y;}} } else if (a == MotionEvent.ACTION_MOVE && dragIdx != -1) { float nx=Math.max(28f*d,Math.min(w-28f*d,x+dragOffX)), ny=Math.max(20f*d,Math.min(h-20f*d,y+dragOffY)); if(dragIdx==0){defLx=lBx=lCx=nx;defLy=lBy=lCy=ny;} else if(dragIdx==1){defCx=cBx=cCx=nx;defCy=cBy=cCy=ny;} else if(dragIdx==2){dpadX=nx;dpadY=ny;} else {Btn b=gb(dragIdx-3);b.cx=nx;b.cy=ny;} invalidate(); } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) dragIdx=-1; return true; } if (false) {
        if (a == MotionEvent.ACTION_DOWN) {
          Btn bA=gb(0),bL=gb(4),bR=gb(5),bZ=gb(6),bS=gb(7); float[] px={defLx,defCx,dpadX,bA.cx,bL.cx,bR.cx,bZ.cx,bS.cx}, py={defLy,defCy,dpadY,bA.cy,bL.cy,bR.cy,bZ.cy,bS.cy}; dragIdx=-1; float bd=72f*d;
          for (int k=0;k<8;k++){float dist=(float)Math.hypot(x-px[k],y-py[k]);if(dist<bd){bd=dist;dragIdx=k;selIdx=k;if(onSel!=null)onSel.run();dragOffX=px[k]-x;dragOffY=py[k]-y;}}
        } else if (a == MotionEvent.ACTION_MOVE && dragIdx != -1) {
          float nx=Math.max(36f*d,Math.min(w-36f*d,x+dragOffX)), ny=Math.max(24f*d,Math.min(h-24f*d,y+dragOffY));
          if(dragIdx==0){defLx=lBx=lCx=nx;defLy=lBy=lCy=ny;} else if(dragIdx==1){defCx=cBx=cCx=nx;defCy=cBy=cCy=ny;} else if(dragIdx==2){dpadX=nx;dpadY=ny;}
          else if(dragIdx==3){Btn bA=gb(0),bB=gb(1),bX=gb(2),bY=gb(3);bA.cx=nx;bA.cy=ny;bB.cx=nx-54f*d;bB.cy=ny+22f*d;bX.cx=nx+48f*d;bX.cy=ny-10f*d;bY.cx=nx-10f*d;bY.cy=ny-48f*d;}
          else{Btn b=gb(dragIdx);b.cx=nx;b.cy=ny;} invalidate();
        } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) dragIdx = -1;
        return true;
      }
      if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) {
        int hm = hitBtn(x, y);
        if (hm != 0) pBtn.put(id, hm);
        else if (dPtr == -1 && Math.hypot(x-dpadX, y-dpadY) <= dpadR*1.25f) { dPtr = id; pBtn.put(id, dpadMask(x, y)); }
        else if (cPtr == -1 && Math.hypot(x-defCx, y-defCy) <= cR*1.45f) { cPtr = id; cBx = defCx; cBy = defCy; cCx = x; cCy = y; }
        else if (lPtr == -1 && x < w*0.46f && y > h*0.22f) { lPtr = id; lBx = Math.max(lR+16f*d, Math.min(w*0.36f, x)); lBy = Math.max(h*0.32f, Math.min(h-lR-16f*d, y)); lCx = x; lCy = y; }
      } else if (a == MotionEvent.ACTION_MOVE) {
        for (int p = 0; p < e.getPointerCount(); p++) {
          int pid = e.getPointerId(p); float px = e.getX(p), py = e.getY(p);
          if (pid == lPtr) { lCx = px; lCy = py; } else if (pid == cPtr) { cCx = px; cCy = py; } else if (pid == dPtr) pBtn.put(pid, dpadMask(px, py));
          else if (pBtn.containsKey(pid)) { int sh = hitBtn(px, py); if ((sh & 0x0F00) != 0) pBtn.put(pid, sh); }
        }
      } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP || a == MotionEvent.ACTION_CANCEL) {
        if (a == MotionEvent.ACTION_CANCEL) { resetAll(); push(); return true; }
        pBtn.remove(id); if (id == lPtr) { lPtr = -1; lBx = lCx = defLx; lBy = lCy = defLy; } if (id == cPtr) { cPtr = -1; cCx = defCx; cCy = defCy; } if (id == dPtr) dPtr = -1;
      }
      push(); invalidate(); return true;
    }
    void push() {
      int b = 0; for (int m : pBtn.values()) b |= m;
      if (hapticsOn && (b & ~lastBtns) != 0) { try { performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP, HapticFeedbackConstants.FLAG_IGNORE_GLOBAL_SETTING); } catch (Throwable ignored) {} }
      lastBtns = b; int sx = 0, sy = 0, cx = 0, cy = 0;
      if (lPtr != -1) { float dx = lCx-lBx, dy = lCy-lBy, dist = (float)Math.hypot(dx,dy), mr = lR*0.86f; if (dist > mr) { dx=(dx/dist)*mr; dy=(dy/dist)*mr; } if (Math.hypot(dx/mr,-dy/mr) > 0.10f) { sx = Math.round((dx/mr)*100f); sy = Math.round((-dy/mr)*100f); } }
      if (cPtr != -1) { float dx = cCx-cBx, dy = cCy-cBy, dist = (float)Math.hypot(dx,dy), mr = cR*0.86f; if (dist > mr) { dx=(dx/dist)*mr; dy=(dy/dist)*mr; } if (Math.hypot(dx/mr,-dy/mr) > 0.12f) { cx = Math.round((dx/mr)*100f); cy = Math.round((-dy/mr)*100f); } }
      long pk = ((long)(b&0xFFFF))|(((long)(sx&0xFF))<<16)|(((long)(sy&0xFF))<<24)|(((long)(cx&0xFF))<<32)|(((long)(cy&0xFF))<<40)|(((long)((b&0x0040)!=0?255:0))<<48)|(((long)((b&0x0020)!=0?255:0))<<56);
      try { nativeSetTouchPad(pk); } catch (Throwable ignored) {}
    }
    int aCol(int rgb, float mul) { return (Math.max(0, Math.min(255, Math.round(255f * uiAlpha * mul))) << 24) | (rgb & 0x00FFFFFF); }
    void drawOct(Canvas c, float cx, float cy, float r, Paint p) { Path ph = new Path(); for (int k=0;k<8;k++){double a=Math.toRadians(22.5+k*45.0);float px=cx+(float)(Math.cos(a)*r),py=cy+(float)(Math.sin(a)*r);if(k==0)ph.moveTo(px,py);else ph.lineTo(px,py);} ph.close(); c.drawPath(ph,p); }
    void drawStick(Canvas c, float bx, float by, float kx, float ky, float r, boolean act, int ac, boolean isC) {
      float dx=kx-bx,dy=ky-by,dist=(float)Math.hypot(dx,dy),mr=r*0.82f; if(dist>mr){kx=bx+(dx/dist)*mr;ky=by+(dy/dist)*mr;}
      fp.setStyle(Paint.Style.FILL); fp.setColor(aCol(0x070B14, act?0.56f:0.40f)); drawOct(c,bx,by,r,fp);
      gp.setStrokeWidth((act?2.2f:1.5f)*d); gp.setColor(aCol(act?ac:0x94A3B8, act?0.92f:0.52f)); drawOct(c,bx,by,r,gp);
      gp.setStrokeWidth(1f*d); gp.setColor(aCol(0xCBD5E1, 0.22f)); c.drawCircle(bx,by,r*0.64f,gp);
      float kr=r*(isC?0.46f:0.44f); fp.setColor(aCol(0x050810,0.72f)); c.drawCircle(kx,ky+2f*d,kr,fp);
      fp.setColor(aCol(isC?0xFACC15:(act?0x38BDF8:0x64748B), act?0.78f:0.48f)); c.drawCircle(kx,ky,kr,fp);
      gp.setStrokeWidth(1.6f*d); gp.setColor(aCol(isC?0xFEF08A:0xF8FAFC, act?0.96f:0.65f)); c.drawCircle(kx,ky,kr,gp);
      if(isC){tp.setColor(aCol(0x0F172A,0.92f));tp.setTextSize(13f*d);c.drawText("C",kx,ky+4.5f*d,tp);} else {gp.setStrokeWidth(1f*d);gp.setColor(aCol(0xFFFFFF,0.35f));c.drawCircle(kx,ky,kr*0.62f,gp);}
    }
    @Override protected void onDraw(Canvas c) {
      drawStick(c,lBx,lBy,lCx,lCy,lR,lPtr!=-1,0x38BDF8,false); drawStick(c,defCx,defCy,cCx,cCy,cR,cPtr!=-1,0xFACC15,true);
      float arm=dpadR*0.34f,len=dpadR*0.96f; Path cr=new Path(); cr.moveTo(dpadX-arm,dpadY-len);cr.lineTo(dpadX+arm,dpadY-len);cr.lineTo(dpadX+arm,dpadY-arm);cr.lineTo(dpadX+len,dpadY-arm);cr.lineTo(dpadX+len,dpadY+arm);cr.lineTo(dpadX+arm,dpadY+arm);cr.lineTo(dpadX+arm,dpadY+len);cr.lineTo(dpadX-arm,dpadY+len);cr.lineTo(dpadX-arm,dpadY+arm);cr.lineTo(dpadX-len,dpadY+arm);cr.lineTo(dpadX-len,dpadY-arm);cr.lineTo(dpadX-arm,dpadY-arm);cr.close();
      fp.setStyle(Paint.Style.FILL);fp.setColor(aCol(0x0A101D,0.62f));c.drawPath(cr,fp);rp.setStyle(Paint.Style.STROKE);rp.setStrokeWidth(1.6f*d);rp.setColor(aCol(0x94A3B8,0.65f));c.drawPath(cr,rp);
      int[] ms={8,4,1,2};String[] gl={"\u25B2","\u25BC","\u25C4","\u25BA"};float[] gx={dpadX,dpadX,dpadX-dpadR*0.62f,dpadX+dpadR*0.62f},gy={dpadY-dpadR*0.62f,dpadY+dpadR*0.62f,dpadY,dpadY};tp.setTextSize(11f*d);
      for(int k=0;k<4;k++){boolean dn=(lastBtns&ms[k])!=0;tp.setColor(aCol(dn?0x38BDF8:0xCBD5E1,dn?1f:0.65f));c.drawText(gl[k],gx[k],gy[k]+4f*d,tp);}
      for(int i=0;i<8;i++){Btn b=gb(i);boolean dn=(lastBtns&b.m)!=0;fp.setStyle(Paint.Style.FILL);fp.setColor(aCol(dn?b.col:0x0B111E,dn?0.72f:0.56f));rp.setStyle(Paint.Style.STROKE);rp.setStrokeWidth((dn?2.4f:1.6f)*d);rp.setColor(aCol(b.col,dn?1f:0.72f));tp.setColor(aCol(dn?0xFFFFFF:b.col,dn?1f:0.92f));
        if(b.kind==0){c.drawCircle(b.cx,b.cy,b.r,fp);c.drawCircle(b.cx,b.cy,b.r,rp);gp.setStrokeWidth(1f*d);gp.setColor(aCol(0xFFFFFF,0.18f));c.drawCircle(b.cx,b.cy,b.r-3f*d,gp);tp.setTextSize((i==0?20f:15f)*d);c.drawText(b.lbl,b.cx,b.cy+(i==0?7f:5.5f)*d,tp);}
        else if(b.kind==1){c.save();c.rotate(b.ang,b.cx,b.cy);RectF rf=new RectF(b.cx-b.w*0.5f,b.cy-b.h*0.5f,b.cx+b.w*0.5f,b.cy+b.h*0.5f);c.drawRoundRect(rf,b.h*0.5f,b.h*0.5f,fp);c.drawRoundRect(rf,b.h*0.5f,b.h*0.5f,rp);c.rotate(-b.ang,b.cx,b.cy);tp.setTextSize(14f*d);c.drawText(b.lbl,b.cx,b.cy+5f*d,tp);c.restore();}
        else{RectF rf=new RectF(b.cx-b.w*0.5f,b.cy-b.h*0.5f,b.cx+b.w*0.5f,b.cy+b.h*0.5f);c.drawRoundRect(rf,b.h*0.5f,b.h*0.5f,fp);c.drawRoundRect(rf,b.h*0.5f,b.h*0.5f,rp);tp.setTextSize(11.5f*d);c.drawText(b.lbl,b.cx,b.cy+4f*d,tp);}
      }
      if(editMode){Btn bA=gb(0),bB=gb(1),bX=gb(2),bY=gb(3),bL=gb(4),bR=gb(5),bZ=gb(6),bS=gb(7);float[] px={defLx,defCx,dpadX,bA.cx,bB.cx,bX.cx,bY.cx,bL.cx,bR.cx,bZ.cx,bS.cx},py={defLy,defCy,dpadY,bA.cy,bB.cy,bX.cy,bY.cy,bL.cy,bR.cy,bZ.cy,bS.cy};gp.setStrokeWidth(2.2f*d);gp.setColor(0xFFFACC15);c.drawCircle(java.lang.reflect.Array.getFloat(px,selIdx),java.lang.reflect.Array.getFloat(py,selIdx),38f*d,gp);tp.setColor(0xFFFACC15);tp.setTextSize(13f*d);c.drawText("DRAG ANY CONTROL \u2022 TAP DONE WHEN FINISHED",getWidth()*0.5f,getHeight()*0.48f,tp);}
    }
  }

  final String[] ACH_NAMES = {"Get the Staff", "Fire Blaster", "Ground Quake", "Freeze Blast", "SharpClaw Disguise", "Staff Booster", "Portal Opener", "Super Quake", "Krazoa Spirit 1 Returned", "Krazoa Spirit 2 Returned", "Krazoa Spirit 3 Returned", "Krazoa Spirit 4 Returned", "Krazoa Spirit 5 Returned", "Krazoa Spirit 6 Returned", "Spellstone: DarkIce Mines", "Spellstone: CloudRunner", "Spellstone: Walled City", "Spellstone: Dragon Rock", "Defeat Galdon", "Defeat the RedEye King", "Defeat Drakor", "Defeat Andross", "200 Scarab Bag", "Hold 200 Scarabs", "Magic Upgrade", "7 Hearts", "Find All 9 Cheat Tokens", "Defeat 100 Enemies", "Defeat 500 Enemies", "Feed Tricky 25 Times", "50% Complete", "100% Complete", "Defeat Andross on Hard Mode", "Die for the First Time"};
  long readAchMask() { if (amUserDir == null || amUserDir.isEmpty()) return 0L; try { java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(new java.io.File(amUserDir, "achievements.dat"))); String ln = br.readLine(); br.close(); if (ln == null) return 0L; String[] p = ln.trim().split("\\s+"); return Long.parseUnsignedLong(p[0], 16); } catch (Throwable t) { return 0L; } }
  TextView achBanner; android.os.Handler achHandler; java.util.ArrayDeque<String> achQueue = new java.util.ArrayDeque<>(); boolean achShowing = false;
  void startAchievementPoll() { achHandler = new android.os.Handler(android.os.Looper.getMainLooper()); final SharedPreferences ap = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); achHandler.postDelayed(new Runnable() { @Override public void run() { try { long m = readAchMask(); long seen = ap.getLong("ach_seen", 0L); long nu = m & ~seen; if (nu != 0L) { ap.edit().putLong("ach_seen", m).apply(); int cnt = Long.bitCount(nu); if (cnt > 3) { achQueue.add(cnt + " achievements unlocked"); } else { for (int k = 0; k < ACH_NAMES.length; k++) if (((nu >>> k) & 1L) != 0L) achQueue.add(ACH_NAMES[k]); } showNextAch(); } } catch (Throwable ignored) {} achHandler.postDelayed(this, 2000); } }, 3000); }
  void showNextAch() { if (achShowing || achQueue.isEmpty()) return; final float d = getResources().getDisplayMetrics().density; if (achBanner == null) { achBanner = new TextView(this); achBanner.setTextColor(0xFFFACC15); achBanner.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); achBanner.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f); achBanner.setPadding(Math.round(16f*d), Math.round(8f*d), Math.round(16f*d), Math.round(8f*d)); GradientDrawable bg = new GradientDrawable(); bg.setColor(0xE6071526); bg.setCornerRadius(8f*d); bg.setStroke(Math.max(1, Math.round(1.5f*d)), 0xFFFACC15); achBanner.setBackground(bg); FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.CENTER_HORIZONTAL); lp.topMargin = Math.round(14f*d); addContentView(achBanner, lp); } achShowing = true; achBanner.setText("★ ACHIEVEMENT UNLOCKED\n" + achQueue.poll()); achBanner.setGravity(Gravity.CENTER); achBanner.setAlpha(0f); achBanner.setVisibility(View.VISIBLE); achBanner.animate().alpha(1f).setDuration(300).withEndAction(() -> achBanner.animate().alpha(0f).setStartDelay(3500).setDuration(400).withEndAction(() -> { achBanner.setVisibility(View.GONE); achShowing = false; showNextAch(); }).start()).start(); }
  // ---- 360 cam toggle + C-Menu button: any controller button, bound from the CONTROLS tab ----
  static String keyLabel(int kc) {
    switch (kc) {
      case KeyEvent.KEYCODE_BUTTON_THUMBR: return "R3"; case KeyEvent.KEYCODE_BUTTON_THUMBL: return "L3";
      case KeyEvent.KEYCODE_BUTTON_A: return "A"; case KeyEvent.KEYCODE_BUTTON_B: return "B"; case KeyEvent.KEYCODE_BUTTON_X: return "X"; case KeyEvent.KEYCODE_BUTTON_Y: return "Y";
      case KeyEvent.KEYCODE_BUTTON_L1: return "LB / L1"; case KeyEvent.KEYCODE_BUTTON_R1: return "RB / R1"; case KeyEvent.KEYCODE_BUTTON_L2: return "LT / L2"; case KeyEvent.KEYCODE_BUTTON_R2: return "RT / R2";
      case KeyEvent.KEYCODE_BUTTON_SELECT: return "Select"; case KeyEvent.KEYCODE_BUTTON_START: return "Start"; case KeyEvent.KEYCODE_BUTTON_MODE: return "Home / Mode";
      case KeyEvent.KEYCODE_DPAD_UP: return "D-Pad Up"; case KeyEvent.KEYCODE_DPAD_DOWN: return "D-Pad Down"; case KeyEvent.KEYCODE_DPAD_LEFT: return "D-Pad Left"; case KeyEvent.KEYCODE_DPAD_RIGHT: return "D-Pad Right";
      default: return KeyEvent.keyCodeToString(kc).replace("KEYCODE_BUTTON_", "").replace("KEYCODE_", "");
    }
  }
  static boolean isThumbKey(int kc) { return kc == KeyEvent.KEYCODE_BUTTON_THUMBL || kc == KeyEvent.KEYCODE_BUTTON_THUMBR; }
  String camRowText(boolean isCam) { if (isCam) return amVals[2] == 0 ? "Off" : (cam360Key == 0 ? "Not Set" : keyLabel(cam360Key) + (isThumbKey(cam360Key) ? " (Double-Tap)" : "")); return cmenuKey == 0 ? "Not Set" : keyLabel(cmenuKey); }
  void set360(int nv) { amVals[1] = nv; writeAmethystCfg(); if (cam360Btn != null) { cam360Btn.setText(nv != 0 ? "360\u00B0 ON" : "360\u00B0"); cam360Btn.setTextColor(nv != 0 ? 0xFFFACC15 : 0xFF38BDF8); } }
  // Buttons the game or the button remap already use. The 360 cam / C-Menu buttons may only take free ones (L3, R3, Select, paddles...).
  boolean keyInUse(int kc) {
    switch (kc) {
      case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_BUTTON_B: case KeyEvent.KEYCODE_BUTTON_X: case KeyEvent.KEYCODE_BUTTON_Y:
      case KeyEvent.KEYCODE_BUTTON_L1: case KeyEvent.KEYCODE_BUTTON_R1: case KeyEvent.KEYCODE_BUTTON_L2: case KeyEvent.KEYCODE_BUTTON_R2: case KeyEvent.KEYCODE_BUTTON_START:
      case KeyEvent.KEYCODE_DPAD_UP: case KeyEvent.KEYCODE_DPAD_DOWN: case KeyEvent.KEYCODE_DPAD_LEFT: case KeyEvent.KEYCODE_DPAD_RIGHT: case KeyEvent.KEYCODE_DPAD_CENTER:
      case KeyEvent.KEYCODE_BACK: return true;
    }
    if (physCustom) for (int k : kcMap) if (k == kc) return true;
    return false;
  }
  // Drops a saved binding that a later button remap took over (falls back to the default, or to Not set).
  void validateCamKeys() {
    android.content.SharedPreferences.Editor ed = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit();
    if (cam360Key != 0 && keyInUse(cam360Key)) { cam360Key = keyInUse(KeyEvent.KEYCODE_BUTTON_THUMBR) ? 0 : KeyEvent.KEYCODE_BUTTON_THUMBR; ed.putInt("cam360_key", cam360Key); }
    if (cmenuKey != 0 && (keyInUse(cmenuKey) || cmenuKey == cam360Key)) { int dk = KeyEvent.KEYCODE_BUTTON_THUMBL; cmenuKey = (keyInUse(dk) || dk == cam360Key) ? 0 : dk; ed.putInt("cmenu_key", cmenuKey); }
    ed.apply();
  }
  void fireCMenu() { try { nativeCMenuButton(); } catch (Throwable ignored) {} }
  // Key down on a controller button. True = it was the 360 toggle or the C-Menu button and is consumed.
  // L3/R3: the toggle needs a double tap and the C-Menu fires on release, so the L3+R3 PDA combo never triggers either.
  boolean camKeyDown(int code) {
    if (code == 0) return false;
    boolean thumb = isThumbKey(code);
    if (amVals[2] != 0 && code == cam360Key) {
      if (thumb) { long now = android.os.SystemClock.uptimeMillis(); if (l3Down && r3Down) return false; if (lastR3ToggleMs == 0L || now - lastR3ToggleMs > 300L) { lastR3ToggleMs = now; return false; } lastR3ToggleMs = 0L; }
      int nv = amVals[1] == 0 ? 1 : 0; set360(nv);
      Toast.makeText(this, nv != 0 ? "360\u00B0 Free Cam: ON" + (cmenuKey != 0 ? "  \u00B7  " + keyLabel(cmenuKey) + " = C-Menu" : "") : "360\u00B0 Free Cam: OFF (C-Menu)", Toast.LENGTH_SHORT).show();
      return true;
    }
    if (amVals[1] != 0 && code == cmenuKey) { if (thumb) { pendingCMenuKey = code; return false; } fireCMenu(); return true; }
    return false;
  }
  boolean bindCamKey(boolean isCam, int kc) {
    if (keyInUse(kc)) { Toast.makeText(this, keyLabel(kc) + " is already used by the game or your button remap. Pick a free button (L3, R3, Select or a paddle).", Toast.LENGTH_LONG).show(); return false; }
    android.content.SharedPreferences.Editor ed = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit();
    if (isCam) {
      if (kc == cmenuKey) { Toast.makeText(this, keyLabel(kc) + " is the C-Menu button. Pick another one.", Toast.LENGTH_SHORT).show(); return false; }
      cam360Key = kc; amVals[2] = 1; ed.putInt("cam360_key", kc).putInt("am_2", 1);
    } else {
      if (amVals[2] != 0 && kc == cam360Key) { Toast.makeText(this, keyLabel(kc) + " is the 360\u00B0 Cam button. Pick another one.", Toast.LENGTH_SHORT).show(); return false; }
      cmenuKey = kc; ed.putInt("cmenu_key", kc);
    }
    ed.apply(); writeAmethystCfg(); return true;
  }
  // "Press any button" popup for the 360 cam toggle (isCam) or the C-Menu button.
  void showKeyCapture(final View anchor, final boolean isCam, final Runnable onDone) {
    final float d = getResources().getDisplayMetrics().density;
    final LinearLayout box = new LinearLayout(this); box.setOrientation(LinearLayout.VERTICAL); box.setPadding(Math.round(16f*d), Math.round(12f*d), Math.round(16f*d), Math.round(12f*d));
    GradientDrawable bg = new GradientDrawable(); bg.setColor(0xF2071526); bg.setCornerRadius(5f*d); bg.setStroke(Math.max(1, Math.round(1.6f*d)), 0xFF38BDF8); box.setBackground(bg);
    TextView t = new TextView(this); t.setText(isCam ? "\u25B8 360\u00B0 CAM BUTTON" : "\u25B8 C-MENU BUTTON (360\u00B0 CAM)"); t.setTextColor(0xFF38BDF8); t.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f); t.setLetterSpacing(0.06f); box.addView(t);
    TextView big = new TextView(this); big.setText("PRESS ANY BUTTON"); big.setTextColor(0xFFFACC15); big.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); big.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f); big.setGravity(Gravity.CENTER); big.setPadding(0, Math.round(10f*d), 0, Math.round(2f*d)); box.addView(big);
    TextView cur = new TextView(this); cur.setText("Now: " + camRowText(isCam)); cur.setTextColor(0xFF93C5FD); cur.setTypeface(Typeface.MONOSPACE); cur.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); cur.setGravity(Gravity.CENTER); box.addView(cur);
    TextView m = new TextView(this); m.setText(isCam ? "Switches the 360\u00B0 camera on and off. Only free buttons work: ones the game and your button remap don't use (L3, R3, Select, paddles), so nothing else changes. L3/R3 need a double tap, so the L3+R3 menu combo still works." : "In 360\u00B0 camera mode, tap it to open the item C-Menu. The C-stick then moves through the menu like normal. Tap it again or press B to close. Only free buttons work: ones the game and your button remap don't use (L3, R3, Select, paddles).");
    m.setTextColor(0xFFE0F2FE); m.setTypeface(Typeface.MONOSPACE); m.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); m.setLineSpacing(3f*d, 1f); m.setPadding(0, Math.round(10f*d), 0, Math.round(12f*d)); box.addView(m);
    LinearLayout btns = new LinearLayout(this); btns.setOrientation(LinearLayout.HORIZONTAL); box.addView(btns, new LinearLayout.LayoutParams(-1, -2));
    int scrW = getResources().getDisplayMetrics().widthPixels;
    final android.widget.PopupWindow pop = new android.widget.PopupWindow(box, Math.min(Math.round(520f*d), scrW - Math.round(32f*d)), -2, true); pop.setElevation(14f*d);
    String[] names = isCam ? new String[]{"Default (R3)", "Off", "Cancel"} : new String[]{"Default (L3)", "Cancel"};
    for (int k = 0; k < names.length; k++) {
      final String nm = names[k]; TextView b = new TextView(this); b.setText(nm); b.setGravity(Gravity.CENTER); b.setTextColor(nm.equals("Cancel") ? 0xFFE0F2FE : 0xFFFACC15); b.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
      b.setPadding(Math.round(8f*d), Math.round(8f*d), Math.round(8f*d), Math.round(8f*d)); b.setFocusable(false); b.setClickable(true); b.setBackground(amRowBg(d));
      b.setOnClickListener(v -> {
        if (nm.equals("Off")) { amVals[2] = 0; getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("am_2", 0).apply(); if (amVals[1] != 0) set360(0); else writeAmethystCfg(); if (cam360Btn != null) cam360Btn.setVisibility(View.GONE); }
        else if (nm.startsWith("Default")) { if (!bindCamKey(isCam, isCam ? KeyEvent.KEYCODE_BUTTON_THUMBR : KeyEvent.KEYCODE_BUTTON_THUMBL)) return; }
        pop.dismiss(); if (onDone != null) onDone.run(); });
      LinearLayout.LayoutParams bl = new LinearLayout.LayoutParams(0, -2, 1f); if (k > 0) bl.leftMargin = Math.round(8f*d); btns.addView(b, bl);
    }
    final long shownAt = android.os.SystemClock.uptimeMillis();
    box.setFocusable(true); box.setFocusableInTouchMode(true);
    box.setOnKeyListener((v, kc, ev) -> {
      if (kc == KeyEvent.KEYCODE_BACK) { if (ev.getAction() == KeyEvent.ACTION_UP) pop.dismiss(); return true; }
      if (!(KeyEvent.isGamepadButton(kc) || (kc >= KeyEvent.KEYCODE_DPAD_UP && kc <= KeyEvent.KEYCODE_DPAD_RIGHT))) return false;
      if (ev.getAction() != KeyEvent.ACTION_DOWN || ev.getRepeatCount() != 0 || ev.getDownTime() < shownAt + 150L) return true;
      if (bindCamKey(isCam, kc)) { pop.dismiss(); if (onDone != null) onDone.run(); }
      return true; });
    pop.showAtLocation(anchor.getRootView(), Gravity.CENTER, 0, 0); box.post(box::requestFocus);
  }
  void showUnlockAllConfirm(final Runnable onConfirm) {
    final float d = getResources().getDisplayMetrics().density;
    final android.app.Dialog dlg = new android.app.Dialog(this, android.R.style.Theme_Translucent_NoTitleBar_Fullscreen);
    FrameLayout root = new FrameLayout(this); root.setBackgroundColor(0xCC020710);
    LinearLayout card = new LinearLayout(this); card.setOrientation(LinearLayout.VERTICAL); card.setGravity(Gravity.CENTER_HORIZONTAL); card.setBackground(pdaFrameBg(d)); card.setPadding(Math.round(22f*d), Math.round(18f*d), Math.round(22f*d), Math.round(18f*d)); card.setClickable(true);
    TextView t = new TextView(this); t.setText("⚠ WARNING ⚠"); t.setTextColor(0xFFF87171); t.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f); t.setGravity(Gravity.CENTER); card.addView(t);
    TextView b = new TextView(this); b.setText("Unlock All Abilities permanently adds every spell, item and upgrade to this save.\n\nIt is tied to the save file you have loaded. The only way to remove it is to erase that save."); b.setTextColor(0xFFE0F2FE); b.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f); b.setGravity(Gravity.CENTER); b.setPadding(0, Math.round(10f*d), 0, Math.round(14f*d)); card.addView(b);
    final android.widget.ProgressBar bar = new android.widget.ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal); bar.setMax(1000); bar.setProgress(0); bar.setProgressTintList(android.content.res.ColorStateList.valueOf(0xFFFACC15)); bar.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF1E293B)); card.addView(bar, new LinearLayout.LayoutParams(-1, Math.round(14f*d)));
    TextView h = new TextView(this); h.setText("HOLD [A] (or press and hold here) to confirm   [B] Cancel"); h.setTextColor(0xFFFACC15); h.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); h.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); h.setGravity(Gravity.CENTER); h.setPadding(0, Math.round(10f*d), 0, 0); card.addView(h);
    int w = Math.min(Math.round(460f*d), Math.round(getResources().getDisplayMetrics().widthPixels * 0.85f));
    root.addView(card, new FrameLayout.LayoutParams(w, -2, Gravity.CENTER));
    final boolean[] holding = new boolean[]{false}; final boolean[] done = new boolean[]{false};
    final android.os.Handler hh = new android.os.Handler(android.os.Looper.getMainLooper());
    final Runnable[] tick = new Runnable[1];
    tick[0] = () -> {
      if (done[0]) return;
      int pr = bar.getProgress();
      if (holding[0]) { pr = Math.min(1000, pr + 8); } else { pr = Math.max(0, pr - 60); }
      bar.setProgress(pr);
      if (pr >= 1000) { done[0] = true; dlg.dismiss(); onConfirm.run(); return; }
      hh.postDelayed(tick[0], 16);
    };
    card.setOnTouchListener((v, ev) -> { int a = ev.getActionMasked(); if (a == android.view.MotionEvent.ACTION_DOWN) holding[0] = true; else if (a == android.view.MotionEvent.ACTION_UP || a == android.view.MotionEvent.ACTION_CANCEL) holding[0] = false; return true; });
    root.setOnClickListener(v -> dlg.dismiss());
    dlg.setOnKeyListener((di, kc, ev) -> {
      if (kc == KeyEvent.KEYCODE_BUTTON_A || kc == KeyEvent.KEYCODE_DPAD_CENTER || kc == KeyEvent.KEYCODE_ENTER) { if (ev.getAction() == KeyEvent.ACTION_DOWN) holding[0] = true; else if (ev.getAction() == KeyEvent.ACTION_UP) holding[0] = false; return true; }
      if ((kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK) && ev.getAction() == KeyEvent.ACTION_DOWN) { dlg.dismiss(); return true; }
      return true;
    });
    dlg.setOnDismissListener(di -> { done[0] = true; applyGameEdgeToEdge20x9(); });
    dlg.setContentView(root, new ViewGroup.LayoutParams(-1, -1)); dlg.show(); applyGameEdgeToEdge20x9();
    hh.post(tick[0]);
  }
  void writeAmethystCfg() { refreshMoonBtn(); if (amUserDir == null || amUserDir.isEmpty()) return; int[] fm = {0, 10, 15, 20, 25, -16, -8}; int fi = java.lang.reflect.Array.getInt(amVals, 4); if (fi < 0 || fi > 6) fi = 0; int fv = java.lang.reflect.Array.getInt(fm, fi); StringBuilder sb = new StringBuilder(); for (int k = 0; k < 42; k++) { if (k > 0) sb.append(' '); sb.append((k == 4) ? fv : ((k == 15 || k == 19 || k == 20 || k == 24 || k == 25) ? 0 : java.lang.reflect.Array.getInt(amVals, k))); } try { java.io.File d = new java.io.File(amUserDir); d.mkdirs(); java.io.FileWriter fw = new java.io.FileWriter(new java.io.File(d, "amethyst_live.cfg"), false); fw.write(sb.toString()); fw.close(); } catch (Throwable ignored) {} }
  void setupAmethystButton() { float d = getResources().getDisplayMetrics().density; aeBtn = new TextView(this); aeBtn.setText(amethystMod ? "AE" : "\u2699"); aeBtn.setTextColor(0xFF38BDF8); aeBtn.setTypeface(Typeface.DEFAULT_BOLD); aeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); aeBtn.setPadding(Math.round(11f*d), Math.round(5f*d), Math.round(11f*d), Math.round(5f*d)); GradientDrawable bg = new GradientDrawable(); bg.setColor(0x88061320); bg.setCornerRadius(99f*d); bg.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); aeBtn.setBackground(bg); FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.END); lp.setMargins(0, Math.round(8f*d), Math.round(12f*d), 0); aeBtn.setVisibility((touchView != null && touchView.getVisibility() == View.VISIBLE) ? View.VISIBLE : View.GONE); aeBtn.setOnClickListener(v -> showAmethystMenu()); addContentView(aeBtn, lp); cam360Btn = new TextView(this); cam360Btn.setText("360\u00B0"); cam360Btn.setTextColor(0xFF38BDF8); cam360Btn.setTypeface(Typeface.DEFAULT_BOLD); cam360Btn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); cam360Btn.setPadding(Math.round(10f*d), Math.round(5f*d), Math.round(10f*d), Math.round(5f*d)); GradientDrawable bg2 = new GradientDrawable(); bg2.setColor(0x88061320); bg2.setCornerRadius(99f*d); bg2.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); cam360Btn.setBackground(bg2); FrameLayout.LayoutParams lp2 = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.END); lp2.setMargins(0, Math.round(8f*d), Math.round(52f*d), 0); cam360Btn.setVisibility((amethystMod && touchView != null && touchView.getVisibility() == View.VISIBLE && java.lang.reflect.Array.getInt(amVals, 2) != 0) ? View.VISIBLE : View.GONE); cam360Btn.setOnClickListener(v -> { if (java.lang.reflect.Array.getInt(amVals, 2) == 0) return; int nv = (java.lang.reflect.Array.getInt(amVals, 1) == 0) ? 1 : 0; java.lang.reflect.Array.setInt(amVals, 1, nv); writeAmethystCfg(); cam360Btn.setText(nv != 0 ? "360\u00B0 ON" : "360\u00B0"); cam360Btn.setTextColor(nv != 0 ? 0xFFFACC15 : 0xFF38BDF8); }); addContentView(cam360Btn, lp2); moonBtn = new TextView(this); moonBtn.setText("MOON"); moonBtn.setTextColor(0xFF38BDF8); moonBtn.setTypeface(Typeface.DEFAULT_BOLD); moonBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f); moonBtn.setPadding(Math.round(16f*d), Math.round(12f*d), Math.round(16f*d), Math.round(12f*d)); final GradientDrawable bg3 = new GradientDrawable(); bg3.setColor(0x88061320); bg3.setCornerRadius(99f*d); bg3.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); moonBtn.setBackground(bg3); FrameLayout.LayoutParams lp3 = new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER_VERTICAL | Gravity.END); lp3.setMargins(0, 0, Math.round(12f*d), 0); moonBtn.setOnTouchListener((v, ev) -> { int a = ev.getActionMasked(); if (a == android.view.MotionEvent.ACTION_DOWN) { setMoonBit(2, true); moonBtn.setTextColor(0xFFFACC15); } else if (a == android.view.MotionEvent.ACTION_UP || a == android.view.MotionEvent.ACTION_CANCEL) { setMoonBit(2, false); moonBtn.setTextColor(0xFF38BDF8); } return true; }); addContentView(moonBtn, lp3); refreshMoonBtn(); }

  android.graphics.drawable.Drawable pdaFrameBg(final float d) {
    return new android.graphics.drawable.Drawable() {
      @Override public void draw(android.graphics.Canvas c) {
        android.graphics.Rect b = getBounds(); float w = b.width(), h = b.height(), cut = 18f * d;
        android.graphics.Path p = new android.graphics.Path(); p.moveTo(cut, 0); p.lineTo(w - cut, 0); p.lineTo(w, cut); p.lineTo(w, h - cut); p.lineTo(w - cut, h); p.lineTo(cut, h); p.lineTo(0, h - cut); p.lineTo(0, cut); p.close();
        android.graphics.Paint fill = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG); fill.setShader(new android.graphics.LinearGradient(0, 0, 0, h, 0xE6071526, 0xEE0C0820, android.graphics.Shader.TileMode.CLAMP)); c.drawPath(p, fill);
        android.graphics.Paint scan = new android.graphics.Paint(); scan.setColor(0x0D38BDF8); for (float y = 4f * d; y < h; y += 6f * d) c.drawRect(2f * d, y, w - 2f * d, y + 1.5f * d, scan);
        android.graphics.Paint edge = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG); edge.setStyle(android.graphics.Paint.Style.STROKE); edge.setStrokeWidth(2.2f * d); edge.setColor(0xFF38BDF8); c.drawPath(p, edge);
        android.graphics.Paint inner = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG); inner.setStyle(android.graphics.Paint.Style.STROKE); inner.setStrokeWidth(1f * d); inner.setColor(0x66A855F7); c.drawRect(6f * d, 6f * d, w - 6f * d, h - 6f * d, inner);
      }
      @Override public void setAlpha(int a) {} @Override public void setColorFilter(android.graphics.ColorFilter cf) {} @Override public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
    };
  }
  static android.graphics.drawable.StateListDrawable amRowBg(float d) {
    GradientDrawable n = new GradientDrawable(); n.setColor(0x550B1F36); n.setCornerRadius(4f*d); n.setStroke(Math.max(1, Math.round(d)), 0x5538BDF8);
    GradientDrawable f = new GradientDrawable(); f.setColor(0xCC13385C); f.setCornerRadius(4f*d); f.setStroke(Math.max(2, Math.round(1.8f*d)), 0xFFFACC15);
    GradientDrawable ed = new GradientDrawable(); ed.setColor(0xEE0E4A6E); ed.setCornerRadius(4f*d); ed.setStroke(Math.max(2, Math.round(2.2f*d)), 0xFF38BDF8);
    android.graphics.drawable.StateListDrawable s = new android.graphics.drawable.StateListDrawable(); s.addState(new int[]{android.R.attr.state_activated}, ed); s.addState(new int[]{android.R.attr.state_focused}, f); s.addState(new int[]{android.R.attr.state_pressed}, f); s.addState(new int[]{}, n); return s;
  }
  static int fhIndexOf(int[] a, int v) { for (int i = 0; i < a.length; i++) if (a[i] == v) return i; return 0; }
  void showAmethystMenu() {
    final float d = getResources().getDisplayMetrics().density;
    final String[] baseTabs = amethystMod ? new String[]{"GRAPHICS", "CAMERA", "CHARACTER", "CONTROLS", "CHEATS", "MODS", "TROPHIES", "QUICK SAVE"} : new String[]{"GRAPHICS", "CONTROLS", "QUICK SAVE"}; final String[] tabs = java.util.Arrays.copyOf(baseTabs, baseTabs.length + 2 + (betterAimLoaded() ? 1 : 0)); tabs[baseTabs.length] = "FILTERS"; tabs[baseTabs.length + 1] = "AUDIO"; if (tabs.length > baseTabs.length + 2) tabs[baseTabs.length + 2] = "AIMING"; final int nTabs = tabs.length;
    // The tab code below is tied to each tab's index, so FILTERS keeps its index at the end and only its place on the
    // strip moves: tabOrder[place on the strip] = tab index. AUDIO and FILTERS sit right after GRAPHICS.
    final int[] tabOrder = new int[nTabs]; { int w = 0; tabOrder[w++] = 0; tabOrder[w++] = baseTabs.length + 1; tabOrder[w++] = baseTabs.length; for (int k = 1; k < nTabs; k++) if (k != baseTabs.length && k != baseTabs.length + 1) tabOrder[w++] = k; }
    final int[][] tabIdx = {{}, {4, 38, 5, 6, 36}, {9, 0, 28}, {2, 35, 3, 7, 8, 11}, {12, 32, 13, 25, 34, 15, 16, 17, 26, 30, 31, 33}, {20, 21, 27, 29, 37, 22}, {}, {}};
    final String[] labels = {"Playable Character", "Camera Mode", "360\u00B0 Cam Button", "Free Cam Recenter", "Field of View", "Camera Y-Axis", "Camera X-Axis", "Staff Aim Y-Axis", "Arwing Y-Axis", "Full Cutscene Fur", "Game Audio (M)", "Bottom-Left Radar", "Infinite Health", "Infinite Magic", "Max Scarabs", "Never Feed Tricky", "Speed Boost", "Moon Jump", "Instant Dialogue Text", "Skip Cutscenes (Start)", "Hard Mode (Damage Taken)", "One-Hit Kills", "Unlock All Abilities", "Camera Distance", "Camera Height", "Max Resources", "Climb Speed (Ladders/Walls)", "Enemy Respawn Delay", "Krystal in Talking Cutscenes", "Easier Overhead Hits", "Perfect Fear Test", "Easy Flame Challenge", "Arwing Invincibility", "Easy OFP Electric Floor", "Max Fuel Cells", "C-Menu Button (360\u00B0)", "360\u00B0 Cam Sensitivity", "Heat Waves", "Arwing Field of View"};
    final String[][] choices = {{"Fox", "Krystal"}, {"Classic (C-Menu)", "360 Free Cam"}, {"Off", "On"}, {"L Trigger", "Z Toggle", "D-Pad Up", "D-Pad Down", "R Trigger"}, {"Default  [\u25A0\u25A1\u25A1\u25A1\u25A1]", "+10\u00B0  [\u25A0\u25A0\u25A1\u25A1\u25A1]", "+15\u00B0  [\u25A0\u25A0\u25A0\u25A1\u25A1]", "+20\u00B0  [\u25A0\u25A0\u25A0\u25A0\u25A1]", "+25\u00B0  [\u25A0\u25A0\u25A0\u25A0\u25A0]", "Closest  [\u25C6\u25C6\u25A1\u25A1\u25A1]", "Closer  [\u25C6\u25A1\u25A1\u25A1\u25A1]"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Off (Vanilla)", "On (Always Full)"}, {"Unmuted", "Muted"}, {"Show", "Hidden"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "1.25x", "1.5x", "2x", "2.5x", "3x"}, {"Off", "Hold Z", "Hold D-Pad Up", "Hold Y", "Hold LB"}, {"Off", "On"}, {"Off", "On"}, {"Off", "2x", "3x"}, {"Off", "On"}, {"Off", "On"}, {"Default", "Closer", "Farther", "Farthest"}, {"Default", "Lower", "Higher", "Highest"}, {"Off", "On"}, {"Normal", "2x", "4x"}, {"Normal", "2x Longer", "4x Longer", "Never"}, {"Switch to Fox", "Keep Krystal"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"-"}, {"Default", "0.5x", "0.75x", "1.25x", "1.5x", "2x", "2.5x", "3x"}, {"On (Original)", "Off"}, {"Default", "+5\u00B0", "+10\u00B0", "+15\u00B0", "+20\u00B0", "+25\u00B0", "+30\u00B0"}};
    final int[] curTab = new int[]{0};
    final android.app.Dialog dlg = new android.app.Dialog(this, android.R.style.Theme_Translucent_NoTitleBar_Fullscreen);
    FrameLayout root = new FrameLayout(this); final Runnable[] closePda = {dlg::dismiss}; root.setBackgroundColor(0x99020710); root.setOnClickListener(v -> closePda[0].run()); LinearLayout card = new LinearLayout(this); card.setClickable(true); card.setOrientation(LinearLayout.VERTICAL); card.setBackground(pdaFrameBg(d)); card.setPadding(Math.round(20f*d), Math.round(14f*d), Math.round(20f*d), Math.round(14f*d));
    LinearLayout hdr = new LinearLayout(this); hdr.setOrientation(LinearLayout.HORIZONTAL); hdr.setGravity(Gravity.CENTER_VERTICAL);
    TextView title = new TextView(this); title.setText(amethystMod ? "EXTRA OPTIONS  //  PDA" : "SETTINGS  //  PDA"); title.setTextColor(0xFF7DD3FC); title.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f); title.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
    TextView ver = new TextView(this); ver.setText(""); ver.setTextColor(0xFFFACC15); ver.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ver.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); TextView closeBtn = new TextView(this); closeBtn.setFocusable(false); closeBtn.setText("\u2715 CLOSE"); closeBtn.setTextColor(0xFFF87171); closeBtn.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); closeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); closeBtn.setPadding(Math.round(9f*d), Math.round(4f*d), Math.round(9f*d), Math.round(4f*d)); GradientDrawable cbg = new GradientDrawable(); cbg.setColor(0x663B0A14); cbg.setCornerRadius(4f*d); cbg.setStroke(Math.max(1, Math.round(d)), 0xFFF87171); closeBtn.setBackground(cbg); closeBtn.setOnClickListener(v -> closePda[0].run()); TextView photoBtn = new TextView(this); photoBtn.setFocusable(false); photoBtn.setText("\u25C9 PHOTO MODE"); photoBtn.setTextColor(0xFFFACC15); photoBtn.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); photoBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); photoBtn.setPadding(Math.round(9f*d), Math.round(4f*d), Math.round(9f*d), Math.round(4f*d)); GradientDrawable pbg = new GradientDrawable(); pbg.setColor(0x66241A05); pbg.setCornerRadius(4f*d); pbg.setStroke(Math.max(1, Math.round(d)), 0xFFFACC15); photoBtn.setBackground(pbg); final Runnable goPhoto = () -> { closePda[0].run(); card.postDelayed(() -> PhotoMode.start(this), 320); }; photoBtn.setOnClickListener(v -> goPhoto.run()); LinearLayout.LayoutParams pbLp = new LinearLayout.LayoutParams(-2, -2); pbLp.rightMargin = Math.round(8f*d);
    hdr.addView(title); hdr.addView(ver); hdr.addView(photoBtn, pbLp); hdr.addView(closeBtn); card.addView(hdr);
    LinearLayout tabBar = new LinearLayout(this); tabBar.setOrientation(LinearLayout.HORIZONTAL); tabBar.setGravity(Gravity.CENTER_VERTICAL); LinearLayout.LayoutParams tbLp = new LinearLayout.LayoutParams(-1, -2); tbLp.topMargin = Math.round(8f*d); tbLp.bottomMargin = Math.round(8f*d);
    TextView lHint = new TextView(this); lHint.setText("[L]"); lHint.setTextColor(0xFF38BDF8); lHint.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); tabBar.addView(lHint); final android.widget.HorizontalScrollView tabScroll = new android.widget.HorizontalScrollView(this); tabScroll.setHorizontalScrollBarEnabled(false); tabScroll.setFillViewport(true); final LinearLayout tabStrip = new LinearLayout(this); tabStrip.setOrientation(LinearLayout.HORIZONTAL); tabScroll.addView(tabStrip, new FrameLayout.LayoutParams(-2, -2)); LinearLayout.LayoutParams tsLp = new LinearLayout.LayoutParams(0, -2, 1f); tsLp.leftMargin = Math.round(6f*d); tsLp.rightMargin = Math.round(6f*d); tabBar.addView(tabScroll, tsLp);
    final TextView[] tabViews = (TextView[]) java.lang.reflect.Array.newInstance(TextView.class, nTabs); final LinearLayout list = new LinearLayout(this); list.setOrientation(LinearLayout.VERTICAL); final Runnable[] rebuild = new Runnable[]{null};

    for (int place = 0; place < nTabs; place++) {
      final int t = tabOrder[place]; final int ti = t; TextView tv = new TextView(this); tv.setText((String) java.lang.reflect.Array.get(tabs, t)); tv.setGravity(Gravity.CENTER); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
      tv.setPadding(Math.round(6f*d), Math.round(5f*d), Math.round(6f*d), Math.round(5f*d)); tv.setPadding(Math.round(12f*d), Math.round(6f*d), Math.round(12f*d), Math.round(6f*d)); tv.setSingleLine(true); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2); lp.leftMargin = Math.round(3f*d); lp.rightMargin = Math.round(3f*d);
      tv.setOnClickListener(v -> { java.lang.reflect.Array.setInt(curTab, 0, ti); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); }); java.lang.reflect.Array.set(tabViews, t, tv); tabStrip.addView(tv, lp);
    }
    TextView rHint = new TextView(this); rHint.setText("[R]"); rHint.setTextColor(0xFF38BDF8); rHint.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); rHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); tabBar.addView(rHint); card.addView(tabBar, tbLp);
    ScrollView sv = new ScrollView(this); sv.setFillViewport(true); sv.addView(list, new FrameLayout.LayoutParams(-1, -2)); card.addView(sv, new LinearLayout.LayoutParams(-1, 0, 1f));
    java.lang.reflect.Array.set(rebuild, 0, (Runnable) () -> {
      int ct = java.lang.reflect.Array.getInt(curTab, 0);
      for (int t = 0; t < nTabs; t++) { TextView tv = (TextView) java.lang.reflect.Array.get(tabViews, t); boolean act = (t == ct); tv.setTextColor(act ? 0xFF04101C : 0xFF93C5FD); GradientDrawable g = new GradientDrawable(); g.setColor(act ? 0xFF38BDF8 : 0x440B1F36); g.setCornerRadius(3f*d); g.setStroke(Math.max(1, Math.round(d)), act ? 0xFFFACC15 : 0x5538BDF8); tv.setBackground(g); if (act) { final TextView selTab = tv; tabScroll.post(() -> tabScroll.smoothScrollTo(Math.max(0, selTab.getLeft() - (tabScroll.getWidth() - selTab.getWidth()) / 2), 0)); } }
      list.removeAllViews(); list.post(() -> pdaGridify(list, d));
      if ("AIMING".equals(tabs[ct])) { buildAimRows(list, d); return; }
      if ("AUDIO".equals(tabs[ct])) { buildAudioRows(list, d); return; }
      if ("FILTERS".equals(tabs[ct])) { buildFilterRows(list, d); return; }
      if (ct == 0) { buildGfxRows(list, d); return; }
      if (!amethystMod && ct == 1) { buildGyroRows(list, d, true); return; }
      if ((!amethystMod && ct == 2) || (amethystMod && ct == 7)) { buildQuickSaveRows(list, d, closePda[0]); return; }
      if (amethystMod && ct == 3) buildGyroRows(list, d, false);
      if (ct == 6) { long am = readAchMask(); int got = Long.bitCount(am & ((1L << ACH_NAMES.length) - 1)); TextView hd = new TextView(this); boolean cheatsOn = false; for (int ci : new int[]{13, 14, 16, 17, 18, 22, 23, 28, 33, 34, 35, 36, 37}) { if (java.lang.reflect.Array.getInt(amVals, ci) != 0) cheatsOn = true; } hd.setText(got + " / " + ACH_NAMES.length + " UNLOCKED" + (cheatsOn ? "   —   TRACKING PAUSED: cheats are on" : "")); hd.setTextColor(cheatsOn ? 0xFFF87171 : 0xFF7DD3FC); hd.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); hd.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); hd.setPadding(0, 0, 0, Math.round(6f*d)); list.addView(hd);
        for (int k = 0; k < ACH_NAMES.length; k++) { boolean on = ((am >>> k) & 1L) != 0L; LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setBackground(amRowBg(d)); row.setPadding(Math.round(12f*d), Math.round(7f*d), Math.round(12f*d), Math.round(7f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(5f*d);
          TextView lk = new TextView(this); lk.setText(ACH_NAMES[k]); lk.setTextColor(on ? 0xFFE0F2FE : 0xFF64748B); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
          TextView st = new TextView(this); st.setText(on ? "★ UNLOCKED" : "LOCKED"); st.setTextColor(on ? 0xFFFACC15 : 0xFF475569); st.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); st.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
          row.addView(lk); row.addView(st); list.addView(row, rlp); if (k == 0) row.post(row::requestFocus); }
        return; }
      int[] idxs = (int[]) java.lang.reflect.Array.get(tabIdx, ct);
      final boolean hardOn = java.lang.reflect.Array.getInt(amVals, 21) != 0;  // Hard Mode = vanilla: cheats + helper mods off (native enforces too)
      final boolean cheatsLocked = hardOn && (ct == 4 || ct == 5);
      if (cheatsLocked) { TextView hn = new TextView(this); hn.setText(ct == 4 ? "⚠ CHEATS ARE OFF WHILE HARD MODE IS ON  ·  TURN HARD MODE OFF TO USE THEM" : "⚠ HARD MODE PLAYS VANILLA  ·  HELPER MODS AND CHEATS ARE OFF"); hn.setTextColor(0xFFF59E0B); hn.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); hn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 9f); hn.setPadding(Math.round(4f*d), Math.round(2f*d), 0, Math.round(6f*d)); list.addView(hn); }
      for (int j = 0; j < java.lang.reflect.Array.getLength(idxs); j++) {
        final int idx = java.lang.reflect.Array.getInt(idxs, j); LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setClickable(true); row.setBackground(amRowBg(d));
        row.setPadding(Math.round(12f*d), Math.round(7f*d), Math.round(12f*d), Math.round(7f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(5f*d);
        TextView lk = new TextView(this); lk.setText((String) java.lang.reflect.Array.get(labels, idx)); lk.setTextColor(0xFFE0F2FE); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
        final TextView tv = new TextView(this); tv.setTextColor(0xFFFACC15); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        String[] c0 = (String[]) java.lang.reflect.Array.get(choices, idx); if (idx == 0) { tv.setText("◂ " + (String) java.lang.reflect.Array.get(c0, java.lang.reflect.Array.getInt(amVals, 12)) + " ▸"); } else { tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c0, java.lang.reflect.Array.getInt(amVals, idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx)))) + " \u25B8"); }
        final java.util.function.IntConsumer step = delta -> {  String[] c = (String[]) java.lang.reflect.Array.get(choices, idx); int len = java.lang.reflect.Array.getLength(c); int next = (java.lang.reflect.Array.getInt(amVals, idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx))) + delta + len) % len; int saveIdx = (idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx))); if (saveIdx == 23 && next != 0) { showUnlockAllConfirm(() -> { java.lang.reflect.Array.setInt(amVals, 23, 1); tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c, 1) + " \u25B8"); amFix(tv, c); getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("am_23", 1).apply(); writeAmethystCfg(); }); return; } java.lang.reflect.Array.setInt(amVals, saveIdx, next); tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c, next) + " \u25B8"); amFix(tv, c); getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("am_" + saveIdx, next).apply(); writeAmethystCfg(); if (saveIdx == 21) { pdaExitEdit(); tv.post(() -> ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run()); } if (saveIdx == 12) { try { nativeSetKrystalSwap(next); } catch (Throwable ignored) {} } };
        if (idx == 2 || idx == 35) {  // 360 cam toggle / C-Menu button: press-any-button bind
          final boolean isCam = idx == 2; tv.setText(camRowText(isCam)); if (!isCam && amVals[2] == 0) { lk.setTextColor(0xFF64748B); tv.setTextColor(0xFF475569); }
          row.setOnClickListener(v -> showKeyCapture(v, isCam, () -> { tv.setText(camRowText(isCam)); tv.setTextColor(0xFFFACC15); lk.setTextColor(0xFFE0F2FE); }));
          row.addView(lk); row.addView(tv); list.addView(row, rlp); if (j == 0) row.post(row::requestFocus); continue;
        }
        amFix(tv, c0); final boolean amDrop = c0.length > 2; if (!amDrop) pdaToggleRows.add(row);
        if (idx == 22) {  // Unlock All is tied to the loaded save slot; only erasing that save removes it
          int us = -1; try { us = nativeUnlockAllState(); } catch (Throwable e) {}
          if (us == 1) { tv.setTextColor(0xFF4ADE80); tv.setText("On · This Save"); row.setOnClickListener(v -> Toast.makeText(this, "Unlocked on this save file. Erase the save to remove it.", Toast.LENGTH_LONG).show()); }
          else if (cheatsLocked) { lk.setTextColor(0xFF64748B); tv.setTextColor(0xFF475569); tv.setText("Locked"); row.setOnClickListener(v -> Toast.makeText(this, "Turn off Hard Mode to use helper mods", Toast.LENGTH_SHORT).show()); }
          else if (us < 0) { tv.setTextColor(0xFF64748B); tv.setText("No Save"); row.setOnClickListener(v -> Toast.makeText(this, "Load a save file first", Toast.LENGTH_SHORT).show()); }
          else { tv.setText("Off"); row.setOnClickListener(v -> showUnlockAllConfirm(() -> { int r = 0; try { r = nativeUnlockAllMark(); } catch (Throwable e) {}
            if (r == 1) tv.post(() -> ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run()); else Toast.makeText(this, "Load a save file first", Toast.LENGTH_SHORT).show(); })); }
          row.addView(lk); row.addView(tv); list.addView(row, rlp); if (j == 0) row.post(row::requestFocus); continue;
        }
        if (cheatsLocked && idx != 20) { lk.setTextColor(0xFF64748B); tv.setTextColor(0xFF475569); tv.setText("Locked"); row.setOnClickListener(v -> Toast.makeText(this, ct == 4 ? "Turn off Hard Mode to use cheats" : "Turn off Hard Mode to use helper mods", Toast.LENGTH_SHORT).show()); row.addView(lk); row.addView(tv); list.addView(row, rlp); if (j == 0) row.post(row::requestFocus); continue; }
        final int amSave = idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx));
        row.setOnClickListener(v -> { if (amDrop) { String[] c = (String[]) java.lang.reflect.Array.get(choices, idx); final int cur = java.lang.reflect.Array.getInt(amVals, amSave); showChoiceDropdown(tv, c, cur, j2 -> step.accept(j2 - cur)); }
          else if (v.isInTouchMode()) step.accept(1); else if (pdaEditRow[0] == v) pdaExitEdit(); else pdaEnterEdit(v, tv); });
        row.setOnKeyListener((v, kc, ev) -> { if (!amDrop && (kc == KeyEvent.KEYCODE_DPAD_LEFT || kc == KeyEvent.KEYCODE_DPAD_RIGHT)) { if (ev.getAction() == KeyEvent.ACTION_DOWN) step.accept(kc == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : 1); return true; } return false; });
        row.addView(lk); row.addView(tv); list.addView(row, rlp); if (j == 0) row.post(row::requestFocus);
      }
    });
    ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run();
    TextView ftr = new TextView(this); ftr.setText(amethystMod ? "[L/R] Tab   [D-Pad] Move   [A] Change   [B] Back   [X] Reset Mods   [Y] Photo Mode" : "[L/R] Tab   [D-Pad] Move   [A] Change   [B] Back   [Y] Photo Mode"); ftr.setTextColor(0xFF7DD3FC); ftr.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ftr.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); ftr.setGravity(Gravity.CENTER); ftr.setPadding(0, Math.round(8f*d), 0, 0); card.addView(ftr);
    int maxW = Math.min(Math.round(820f*d), Math.round(getResources().getDisplayMetrics().widthPixels * 0.90f)); int maxH = Math.round(getResources().getDisplayMetrics().heightPixels * 0.92f);
    root.addView(card, new FrameLayout.LayoutParams(maxW, maxH, Gravity.CENTER)); dlg.setContentView(root, new ViewGroup.LayoutParams(-1, -1));
    final boolean[] thumbs = {false, false}; final long pdaOpenedAt = android.os.SystemClock.uptimeMillis();
    dlg.setOnKeyListener((dIf, kc, ev) -> {
      if (kc == KeyEvent.KEYCODE_BUTTON_THUMBL || kc == KeyEvent.KEYCODE_BUTTON_THUMBR) {  // L3/R3 never reach the rows; L3+R3 closes
        // Only presses that began after the menu opened count: controllers re-send the opening L3+R3.
        boolean dn = ev.getAction() == KeyEvent.ACTION_DOWN && ev.getDownTime() > pdaOpenedAt; thumbs[kc == KeyEvent.KEYCODE_BUTTON_THUMBL ? 0 : 1] = dn;
        if (dn && ev.getRepeatCount() == 0 && thumbs[0] && thumbs[1]) closePda[0].run();
        return true;
      }
      if (kc == KeyEvent.KEYCODE_DPAD_LEFT || kc == KeyEvent.KEYCODE_DPAD_RIGHT) {  // On/Off rows: left/right change the value; other rows: hop columns
        if (pdaEditRow[0] != null && pdaEditRow[0] == dlg.getCurrentFocus()) return false;
        if (ev.getAction() == KeyEvent.ACTION_DOWN) {
          View cf = dlg.getCurrentFocus();
          if (cf != null && cf.getParent() instanceof LinearLayout && cf.getParent() != list) {
            LinearLayout pr = (LinearLayout) cf.getParent();
            if (pr.getOrientation() == LinearLayout.HORIZONTAL && pr.getParent() == list) {
              int at = pr.indexOfChild(cf), to = at + (kc == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : 1);
              if (to >= 0 && to < pr.getChildCount() && pr.getChildAt(to).isFocusable()) pr.getChildAt(to).requestFocus();
            }
          }
        }
        return true;
      }
      if (pdaEditRow[0] != null) {  // editing an On/Off row: B (or up/down) returns to free select
        if (pdaEditRow[0] != dlg.getCurrentFocus()) pdaExitEdit();
        else if (kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK || kc == KeyEvent.KEYCODE_DPAD_UP || kc == KeyEvent.KEYCODE_DPAD_DOWN) { if (ev.getAction() == KeyEvent.ACTION_DOWN && ev.getRepeatCount() == 0) pdaExitEdit(); return true; }
      }
      if (ev.getAction() == KeyEvent.ACTION_DOWN) {
        if ((kc == KeyEvent.KEYCODE_DPAD_DOWN || kc == KeyEvent.KEYCODE_DPAD_UP) && list.getChildCount() > 0) {
          View cf = dlg.getCurrentFocus(); boolean inList = false; for (View pv = cf; pv != null; pv = (pv.getParent() instanceof View) ? (View) pv.getParent() : null) if (pv == list) { inList = true; break; }
          if (!inList) { java.util.ArrayList<View> fs = list.getFocusables(View.FOCUS_DOWN); if (!fs.isEmpty()) fs.get(0).requestFocus(); return true; }

        }
        if (kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK) { if (ev.getAction() == KeyEvent.ACTION_DOWN && ev.getRepeatCount() == 0) closePda[0].run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_Y && ev.getRepeatCount() == 0) { goPhoto.run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_L1) { java.lang.reflect.Array.setInt(curTab, 0, tabOrder[(fhIndexOf(tabOrder, java.lang.reflect.Array.getInt(curTab, 0)) + nTabs - 1) % nTabs]); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_R1) { java.lang.reflect.Array.setInt(curTab, 0, tabOrder[(fhIndexOf(tabOrder, java.lang.reflect.Array.getInt(curTab, 0)) + 1) % nTabs]); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_X && amethystMod && java.lang.reflect.Array.getInt(curTab, 0) != 0 && java.lang.reflect.Array.getInt(curTab, 0) < 6) { SharedPreferences.Editor ed = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit(); for (int k = 0; k < 42; k++) { int dv = (k == 2) ? 1 : 0; java.lang.reflect.Array.setInt(amVals, k, dv); ed.putInt("am_" + k, dv); } try { nativeSetKrystalSwap(0); } catch (Throwable ignored) {} ed.apply(); writeAmethystCfg(); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
      } return false;
    });
    dlg.setOnShowListener(dIf -> { java.util.ArrayList<View> fs = list.getFocusables(View.FOCUS_DOWN); if (!fs.isEmpty()) { View first = fs.get(0); first.requestFocusFromTouch(); first.requestFocus(); } });
    dlg.setOnDismissListener(dIf -> { pdaEditRow[0] = null; pdaEditTv[0] = null; applyGameEdgeToEdge20x9(); });
    if (dlg.getWindow() != null) dlg.getWindow().setWindowAnimations(0);
    final View[] pdaParts = {hdr, tabBar, sv, ftr};
    closePda[0] = () -> pdaPowerOff(dlg, root, card, pdaParts);
    immersiveShow(dlg); applyGameEdgeToEdge20x9();
    pdaPowerOn(root, card, pdaParts, maxH, d);
  }
}
