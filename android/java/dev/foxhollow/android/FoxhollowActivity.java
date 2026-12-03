package dev.foxhollow.android;
import android.app.ActivityManager; import android.content.*; import android.graphics.*;
import android.graphics.drawable.GradientDrawable; import android.os.*; import android.system.Os;
import android.text.*; import android.text.style.ForegroundColorSpan; import android.util.TypedValue;
import android.view.*; import android.widget.*; import java.io.*; import dev.encounter.borealis.BorealisActivity;

public class FoxhollowActivity extends BorealisActivity { public static native long nativeGetFrameStats();
    static native void nativeSetKrystalSwap(int v);
    static native void nativeSetMoonHeld(int v);
    int lastNativeFrames = -1; long lastStatNs = 0;
  TextView hudView; Handler hudHandler; Choreographer.FrameCallback frameCb;
  long lastFrameNs = 0, secStartNs = 0; int frameCnt = 0, totalFrames = 0; boolean bootCleared = false; float curFps = 0f, curMs = 0f; volatile long cachedKhz = 0; volatile float cachedTemp = 0f; volatile String cachedBat = null; volatile long cachedRamKb = 0L;
  boolean sFps, sFt, sTemp, sBat, sRam, sCpu, isNarrow, touchEnabled, touchHaptics, touchHybrid; float touchScale = 1.0f; int hudPos = 0, hudSize = 1; GcTouchView touchView; LinearLayout touchBar; TextView touchPill, alphaPill, editPill, resetPill, aeBtn, cam360Btn, moonBtn; int moonMask = 0; boolean amethystMod = false, l3Down = false, r3Down = false; long lastR3ToggleMs = 0L; boolean r3SwallowUp = false; int prevCamModeBeforeR3 = 0; String amUserDir = null; int[] amVals = (int[]) java.lang.reflect.Array.newInstance(int.class, 40); public static native void nativeSetTouchPad(long p); public static native void nativeSetPhysPad(int m, int en); int physMask = 0; boolean physCustom = false; final int[] kcMap = new int[]{96,97,99,100,102,103,105,108,19,20,21,22}; final int[] gcBits = new int[]{0x0100,0x0200,0x0400,0x0800,0x0040,0x0020,0x0010,0x1000,0x0008,0x0004,0x0001,0x0002};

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
  @Override protected void onResume() { super.onResume(); applyGameEdgeToEdge20x9(); }
  @Override protected void onCreate(Bundle savedInstanceState) {
    Intent i = getIntent();
    if (i != null) {
      String[] keys = {"FOXHOLLOW_USER_DIR","FOXHOLLOW_CACHE_DIR","FOXHOLLOW_DISC","FOXHOLLOW_MEMORY_CARD","FOXHOLLOW_AUTOSAVE","FOXHOLLOW_REFLECTIONS","FOXHOLLOW_HD_TEXTURES","FOXHOLLOW_HOLD_A","FOXHOLLOW_BTN_REMAP","FOXHOLLOW_RENDER_SCALE","FOXHOLLOW_SCREEN_STYLE","FOXHOLLOW_FRAME_LIMIT","FOXHOLLOW_VSYNC","FOXHOLLOW_ANISO","FOXHOLLOW_RENDERER","FOXHOLLOW_LANGUAGE","FOXHOLLOW_DEBUG"};
      for (String k : keys) { String v = i.getStringExtra(k); if (v != null && !v.isEmpty()) try { Os.setenv(k, v, true); } catch (Throwable ignored) {} } try { boolean rm = getPackageName().endsWith(".remaster"); Os.setenv("FOXHOLLOW_REMASTER", rm ? "1" : "0", true); if (rm) { Os.setenv("FOXHOLLOW_TEXLOG", "1", true); Os.setenv("FOXHOLLOW_TEXTURE_DUMPS", "1", true); } } catch (Throwable ignored) {}
      try { Os.setenv("FOXHOLLOW_SHOW_FPS", "0", true); Os.setenv("FOXHOLLOW_SHOW_TEMP", "0", true); } catch (Throwable ignored) {}
      String r = i.getStringExtra("FOXHOLLOW_RENDERER"); if (r != null && !r.isEmpty()) try { Os.setenv("FOXHOLLOW_BACKEND", r, true); } catch (Throwable ignored) {}
      String icd = i.getStringExtra("CUSTOM_VK_ICD"); if (icd != null && !icd.isEmpty()) try { Os.setenv("VK_ICD_FILENAMES", icd, true); Os.setenv("VK_DRIVER_FILES", icd, true); } catch (Throwable ignored) {}
      sFps = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_FPS")); sFt = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_FRAMETIME"));
      sTemp = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_TEMP")); sBat = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_BATTERY"));
      sRam = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_RAM")); sCpu = "1".equals(i.getStringExtra("FOXHOLLOW_SHOW_CPU_FREQ")); amUserDir = i.getStringExtra("FOXHOLLOW_USER_DIR"); amethystMod = "1".equals(i.getStringExtra("FOXHOLLOW_AMETHYST_MOD")); if (amethystMod) { SharedPreferences ap = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); for (int k = 0; k < 40; k++) { int av = ap.getInt("am_" + k, k == 2 ? 1 : 0); if (k == 2 && (av < 0 || av > 1)) av = 1; java.lang.reflect.Array.setInt(amVals, k, av); } java.lang.reflect.Array.setInt(amVals, 1, 0); ap.edit().putInt("am_1", 0).apply(); lastR3ToggleMs = 0L; writeAmethystCfg(); try { nativeSetKrystalSwap(java.lang.reflect.Array.getInt(amVals, 12)); } catch (Throwable ignored) {} }
      try { hudPos = Integer.parseInt(i.getStringExtra("FOXHOLLOW_STAT_POS")); } catch (Throwable ignored) {}
      try { hudSize = Integer.parseInt(i.getStringExtra("FOXHOLLOW_STAT_SIZE")); } catch (Throwable ignored) {}
    }
    isNarrow = i != null && "narrow".equals(i.getStringExtra("FOXHOLLOW_SCREEN_STYLE")); touchEnabled = i != null && "1".equals(i.getStringExtra("FOXHOLLOW_TOUCH_CONTROLS")); touchHybrid = i != null && "1".equals(i.getStringExtra("FOXHOLLOW_TOUCH_HYBRID")); SharedPreferences cp = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE); physCustom = cp.getBoolean("kc_custom", false); for(int k=0;k<12;k++) java.lang.reflect.Array.setInt(kcMap,k,cp.getInt("kc_"+k,java.lang.reflect.Array.getInt(kcMap,k))); touchHaptics = i == null || !"0".equals(i.getStringExtra("FOXHOLLOW_TOUCH_HAPTICS")); try { String sc = i != null ? i.getStringExtra("FOXHOLLOW_TOUCH_SCALE") : null; if (sc != null) touchScale = Float.parseFloat(sc); } catch (Throwable ignored) {}
    try { Os.setenv("FOXHOLLOW_FRAME_LIMIT", "60", true); } catch (Throwable ignored) {} super.onCreate(savedInstanceState); try { startAchievementPoll(); } catch (Throwable ignored) {} if (amethystMod) { try { nativeSetKrystalSwap(java.lang.reflect.Array.getInt(amVals, 12) != 0 ? 1 : 0); } catch (Throwable ignored) {} } applyGameEdgeToEdge20x9(); try { getWindow().getDecorView().requestUnbufferedDispatch(InputDevice.SOURCE_ANY); } catch (Throwable ignored) {} if (Build.VERSION.SDK_INT >= 24) { try { getWindow().setSustainedPerformanceMode(true); } catch (Throwable ignored) {} }
    if (isNarrow) {
      getWindow().getDecorView().setBackgroundColor(0xFF000000);
      View dv = getWindow().getDecorView(); dv.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or2, ob) -> applyNarrowSurface(dv)); dv.post(() -> applyNarrowSurface(dv));
    }
    getWindow().getDecorView().post(() -> { try { startBootGuardWatchdog(); } catch (Throwable ignored) {} }); if (sFps || sFt || sTemp || sBat || sRam || sCpu) getWindow().getDecorView().post(() -> { try { setupHudOverlay(); } catch (Throwable ignored) {} }); getWindow().getDecorView().post(() -> { try { setupTouchOverlay(); } catch (Throwable ignored) {} }); if (amethystMod) getWindow().getDecorView().post(() -> { try { setupAmethystButton(); } catch (Throwable ignored) {} });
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
  void setupHudOverlay() {
    float d = getResources().getDisplayMetrics().density;
    hudView = new TextView(this); hudView.setTextColor(0xFFF8FAFC); hudView.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
    hudView.setIncludeFontPadding(false); hudView.setTextSize(TypedValue.COMPLEX_UNIT_SP, hudSize == 0 ? 9.5f : (hudSize == 2 ? 13f : 11f));
    GradientDrawable bg = new GradientDrawable(); bg.setColor(0x78060A12); bg.setCornerRadius(9f * d);
    hudView.setBackground(bg); hudView.setPadding(Math.round(8f * d), Math.round(3f * d), Math.round(8f * d), Math.round(3f * d));
    int grav = hudPos == 1 ? (Gravity.TOP | Gravity.END) : hudPos == 2 ? (Gravity.BOTTOM | Gravity.START) : hudPos == 3 ? (Gravity.BOTTOM | Gravity.END) : (Gravity.TOP | Gravity.START);
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, grav); lp.setMargins(Math.round(4f * d), Math.round(3f * d), Math.round(4f * d), Math.round(3f * d)); addContentView(hudView, lp);
    Thread statBg = new Thread(() -> { while (!isFinishing()) { try { if (sCpu) cachedKhz = readMaxCpuKhz(); if (sTemp) cachedTemp = readTempC(); if (sBat) cachedBat = readBatteryStr(); if (sRam) cachedRamKb = readGameRamKb(); Thread.sleep(1000); } catch (Throwable ignored) {} } }); statBg.setDaemon(true); statBg.start(); hudHandler = new Handler(Looper.getMainLooper());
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
    if (sTemp) { float tc = cachedTemp; if (tc > 0f) addSeg(sb, "", String.format("%.1f\u00B0C", tc), tc >= 75f ? 0xFFF87171 : 0xFFFDE68A); }
    if (sRam) { long kb = cachedRamKb; if (kb > 0) addSeg(sb, "RAM", kb >= 1048576L ? String.format("%.2fG", kb / 1048576f) : String.format("%dM", kb / 1024L), 0xFFCBD5E1); }
    if (sBat && cachedBat != null) { addSeg(sb, "BAT", cachedBat, 0xFF67E8F9); }
    return sb;
  }
  @Override public void onWindowFocusChanged(boolean hasFocus) { super.onWindowFocusChanged(hasFocus); if (hasFocus) { applyGameEdgeToEdge20x9(); if (isNarrow) applyNarrowSurface(getWindow().getDecorView()); } }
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

  String readBatteryStr() { try { BatteryManager bm = (BatteryManager) getSystemService(BATTERY_SERVICE); int pct = bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY); int ua = Math.abs(bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CURRENT_NOW)); return ua > 1000 ? String.format("%d%% (%.1fW)", pct, (ua / 1000000f) * 3.85f) : (pct + "%"); } catch (Throwable ignored) { return null; } }
  long readMaxCpuKhz() { long best = 0; for (int c = 0; c < 8; c++) { try (BufferedReader br = new BufferedReader(new FileReader("/sys/devices/system/cpu/cpu" + c + "/cpufreq/scaling_cur_freq"))) { long v = Long.parseLong(br.readLine().trim()); if (v > best) best = v; } catch (Throwable ignored) {} } return best; }
  float readTempC() { for (int z = 0; z < 16; z++) { try (BufferedReader br = new BufferedReader(new FileReader("/sys/class/thermal/thermal_zone" + z + "/temp"))) { float v = Float.parseFloat(br.readLine().trim()); if (v > 1000f) v /= 1000f; if (v >= 20f && v <= 115f) return v; } catch (Throwable ignored) {} } Intent bi = registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED)); return bi != null ? bi.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0) / 10f : 0f; }

  void applyNarrowSurface(View v) {
    if (v instanceof SurfaceView) {
      android.util.DisplayMetrics dm = getResources().getDisplayMetrics();
      int sw = dm.widthPixels, sh = dm.heightPixels;
      if (Build.VERSION.SDK_INT >= 30) { android.graphics.Rect rb = getWindowManager().getMaximumWindowMetrics().getBounds(); if (rb.width() > 0 && rb.height() > 0) { sw = rb.width(); sh = rb.height(); } }
      int fullW = Math.max(sw, sh), fullH = Math.min(sw, sh);
      int w43 = Math.min(fullW, Math.round(fullH * 4f / 3f));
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
  void setTouchVis(boolean v) { if (aeBtn != null) aeBtn.setVisibility((amethystMod && v) ? View.VISIBLE : View.GONE); if (touchView==null) return; touchView.editMode=false; touchView.setVisibility(v?View.VISIBLE:View.GONE); if (!v) { touchView.resetAll(); try { nativeSetTouchPad(0L); } catch (Throwable ignored) {} } refreshTopBar(); refreshMoonBtn(); }
  void setMoonBit(int bit, boolean on) { int m = on ? (moonMask | bit) : (moonMask & ~bit); if (m == moonMask) return; moonMask = m; try { nativeSetMoonHeld(m); } catch (Throwable ignored) {} }
  void refreshMoonBtn() { if (moonBtn == null) return; boolean vis = amethystMod && touchView != null && touchView.getVisibility() == View.VISIBLE && java.lang.reflect.Array.getInt(amVals, 18) != 0; moonBtn.setVisibility(vis ? View.VISIBLE : View.GONE); if (!vis) setMoonBit(2, false); }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
    int kc = e.getKeyCode();
    if (kc == KeyEvent.KEYCODE_BUTTON_L1 && (e.getAction() == KeyEvent.ACTION_DOWN || e.getAction() == KeyEvent.ACTION_UP)) { setMoonBit(1, e.getAction() == KeyEvent.ACTION_DOWN); } if (amethystMod && (kc == KeyEvent.KEYCODE_BUTTON_THUMBL || kc == KeyEvent.KEYCODE_BUTTON_THUMBR)) { boolean dn = (e.getAction() == KeyEvent.ACTION_DOWN); boolean upEv = (e.getAction() == KeyEvent.ACTION_UP); if (kc == KeyEvent.KEYCODE_BUTTON_THUMBL) l3Down = dn; else r3Down = dn; if (dn && l3Down && r3Down && e.getRepeatCount() == 0) { l3Down = false; r3Down = false; lastR3ToggleMs = 0L; showAmethystMenu(); return true; } if (upEv && kc == KeyEvent.KEYCODE_BUTTON_THUMBR && r3SwallowUp) { r3SwallowUp = false; return true; } if (dn && kc == KeyEvent.KEYCODE_BUTTON_THUMBR && !l3Down && e.getRepeatCount() == 0 && java.lang.reflect.Array.getInt(amVals, 2) != 0) { long nowMs = android.os.SystemClock.uptimeMillis(); if (lastR3ToggleMs != 0L && nowMs - lastR3ToggleMs <= 300L) { lastR3ToggleMs = 0L; r3SwallowUp = true; int nv = (java.lang.reflect.Array.getInt(amVals, 1) == 0) ? 1 : 0; java.lang.reflect.Array.setInt(amVals, 1, nv); writeAmethystCfg(); if (cam360Btn != null) { cam360Btn.setText(nv != 0 ? "360° ON" : "360°"); cam360Btn.setTextColor(nv != 0 ? 0xFFFACC15 : 0xFF38BDF8); } Toast.makeText(this, nv != 0 ? "360° Free Cam: ON" : "360° Free Cam: OFF (C-Menu)", Toast.LENGTH_SHORT).show(); return true; } lastR3ToggleMs = nowMs; } }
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
  @Override public boolean dispatchGenericMotionEvent(MotionEvent e) { if ((e.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK&&(Math.abs(e.getAxisValue(MotionEvent.AXIS_X))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Y))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Z))>0.25f||Math.abs(e.getAxisValue(MotionEvent.AXIS_RZ))>0.25f)) { if (cam360Btn != null) cam360Btn.setVisibility(View.GONE); if (aeBtn != null) aeBtn.setVisibility(View.GONE); if (touchView != null && touchView.getVisibility() == View.VISIBLE) setTouchVis(false); } return super.dispatchGenericMotionEvent(e); }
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
  void showUnlockAllConfirm(final Runnable onConfirm) {
    final float d = getResources().getDisplayMetrics().density;
    final android.app.Dialog dlg = new android.app.Dialog(this, android.R.style.Theme_Translucent_NoTitleBar_Fullscreen);
    FrameLayout root = new FrameLayout(this); root.setBackgroundColor(0xCC020710);
    LinearLayout card = new LinearLayout(this); card.setOrientation(LinearLayout.VERTICAL); card.setGravity(Gravity.CENTER_HORIZONTAL); card.setBackground(pdaFrameBg(d)); card.setPadding(Math.round(22f*d), Math.round(18f*d), Math.round(22f*d), Math.round(18f*d)); card.setClickable(true);
    TextView t = new TextView(this); t.setText("⚠ WARNING ⚠"); t.setTextColor(0xFFF87171); t.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f); t.setGravity(Gravity.CENTER); card.addView(t);
    TextView b = new TextView(this); b.setText("Unlock All Abilities permanently adds every spell, item and upgrade to this save.\n\nThis CANNOT be undone for this save, even if you turn the option off later."); b.setTextColor(0xFFE0F2FE); b.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f); b.setGravity(Gravity.CENTER); b.setPadding(0, Math.round(10f*d), 0, Math.round(14f*d)); card.addView(b);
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
  void writeAmethystCfg() { refreshMoonBtn(); if (amUserDir == null || amUserDir.isEmpty()) return; int[] fm = {0, 10, 15, 20, 25, -16, -8}; int fi = java.lang.reflect.Array.getInt(amVals, 4); if (fi < 0 || fi > 6) fi = 0; int fv = java.lang.reflect.Array.getInt(fm, fi); StringBuilder sb = new StringBuilder(); for (int k = 0; k < 40; k++) { if (k > 0) sb.append(' '); sb.append((k == 4) ? fv : ((k == 15 || k == 19 || k == 20 || k == 24 || k == 25) ? 0 : java.lang.reflect.Array.getInt(amVals, k))); } try { java.io.File d = new java.io.File(amUserDir); d.mkdirs(); java.io.FileWriter fw = new java.io.FileWriter(new java.io.File(d, "amethyst_live.cfg"), false); fw.write(sb.toString()); fw.close(); } catch (Throwable ignored) {} }
  void setupAmethystButton() { float d = getResources().getDisplayMetrics().density; aeBtn = new TextView(this); aeBtn.setText("AE"); aeBtn.setTextColor(0xFF38BDF8); aeBtn.setTypeface(Typeface.DEFAULT_BOLD); aeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); aeBtn.setPadding(Math.round(11f*d), Math.round(5f*d), Math.round(11f*d), Math.round(5f*d)); GradientDrawable bg = new GradientDrawable(); bg.setColor(0x88061320); bg.setCornerRadius(99f*d); bg.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); aeBtn.setBackground(bg); FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.END); lp.setMargins(0, Math.round(8f*d), Math.round(12f*d), 0); aeBtn.setVisibility((touchView != null && touchView.getVisibility() == View.VISIBLE) ? View.VISIBLE : View.GONE); aeBtn.setOnClickListener(v -> showAmethystMenu()); addContentView(aeBtn, lp); cam360Btn = new TextView(this); cam360Btn.setText("360\u00B0"); cam360Btn.setTextColor(0xFF38BDF8); cam360Btn.setTypeface(Typeface.DEFAULT_BOLD); cam360Btn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); cam360Btn.setPadding(Math.round(10f*d), Math.round(5f*d), Math.round(10f*d), Math.round(5f*d)); GradientDrawable bg2 = new GradientDrawable(); bg2.setColor(0x88061320); bg2.setCornerRadius(99f*d); bg2.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); cam360Btn.setBackground(bg2); FrameLayout.LayoutParams lp2 = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.END); lp2.setMargins(0, Math.round(8f*d), Math.round(52f*d), 0); cam360Btn.setVisibility((touchView != null && touchView.getVisibility() == View.VISIBLE && java.lang.reflect.Array.getInt(amVals, 2) != 0) ? View.VISIBLE : View.GONE); cam360Btn.setOnClickListener(v -> { if (java.lang.reflect.Array.getInt(amVals, 2) == 0) return; int nv = (java.lang.reflect.Array.getInt(amVals, 1) == 0) ? 1 : 0; java.lang.reflect.Array.setInt(amVals, 1, nv); writeAmethystCfg(); cam360Btn.setText(nv != 0 ? "360\u00B0 ON" : "360\u00B0"); cam360Btn.setTextColor(nv != 0 ? 0xFFFACC15 : 0xFF38BDF8); }); addContentView(cam360Btn, lp2); moonBtn = new TextView(this); moonBtn.setText("MOON"); moonBtn.setTextColor(0xFF38BDF8); moonBtn.setTypeface(Typeface.DEFAULT_BOLD); moonBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f); moonBtn.setPadding(Math.round(16f*d), Math.round(12f*d), Math.round(16f*d), Math.round(12f*d)); final GradientDrawable bg3 = new GradientDrawable(); bg3.setColor(0x88061320); bg3.setCornerRadius(99f*d); bg3.setStroke(Math.max(1, Math.round(1.3f*d)), 0xCC38BDF8); moonBtn.setBackground(bg3); FrameLayout.LayoutParams lp3 = new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER_VERTICAL | Gravity.END); lp3.setMargins(0, 0, Math.round(12f*d), 0); moonBtn.setOnTouchListener((v, ev) -> { int a = ev.getActionMasked(); if (a == android.view.MotionEvent.ACTION_DOWN) { setMoonBit(2, true); moonBtn.setTextColor(0xFFFACC15); } else if (a == android.view.MotionEvent.ACTION_UP || a == android.view.MotionEvent.ACTION_CANCEL) { setMoonBit(2, false); moonBtn.setTextColor(0xFF38BDF8); } return true; }); addContentView(moonBtn, lp3); refreshMoonBtn(); }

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
  android.graphics.drawable.StateListDrawable amRowBg(float d) {
    GradientDrawable n = new GradientDrawable(); n.setColor(0x550B1F36); n.setCornerRadius(4f*d); n.setStroke(Math.max(1, Math.round(d)), 0x5538BDF8);
    GradientDrawable f = new GradientDrawable(); f.setColor(0xCC13385C); f.setCornerRadius(4f*d); f.setStroke(Math.max(2, Math.round(1.8f*d)), 0xFFFACC15);
    android.graphics.drawable.StateListDrawable s = new android.graphics.drawable.StateListDrawable(); s.addState(new int[]{android.R.attr.state_focused}, f); s.addState(new int[]{android.R.attr.state_pressed}, f); s.addState(new int[]{}, n); return s;
  }
  void showAmethystMenu() {
    final float d = getResources().getDisplayMetrics().density;
    final String[] tabs = {"CAMERA", "CHARACTER", "CONTROLS", "CHEATS", "MODS", "TROPHIES"};
    final int[][] tabIdx = {{4, 5, 6}, {9, 0, 28}, {2, 3, 7, 8, 11}, {12, 32, 13, 25, 34, 15, 16, 17, 26, 30, 31, 33}, {20, 21, 27, 29, 22}, {}};
    final String[] labels = {"Playable Character", "Camera Mode", "R3 360\u00B0 Cam Toggle", "Free Cam Recenter", "Field of View", "Camera Y-Axis", "Camera X-Axis", "Staff Aim Y-Axis", "Arwing Y-Axis", "Full Cutscene Fur", "Game Audio (M)", "Bottom-Left Radar", "Infinite Health", "Infinite Magic", "Max Scarabs", "Never Feed Tricky", "Speed Boost", "Moon Jump", "Instant Dialogue Text", "Skip Cutscenes (Start)", "Hard Mode (Damage Taken)", "One-Hit Kills", "Unlock All Abilities", "Camera Distance", "Camera Height", "Max Resources", "Climb Speed (Ladders/Walls)", "Enemy Respawn Delay", "Krystal in Talking Cutscenes", "Easier Overhead Hits", "Perfect Fear Test", "Easy Flame Challenge", "Arwing Invincibility", "Easy OFP Electric Floor", "Max Fuel Cells"};
    final String[][] choices = {{"Fox", "Krystal"}, {"Classic (C-Menu)", "360 Free Cam"}, {"Off", "On"}, {"L Trigger", "Z Toggle", "D-Pad Up", "D-Pad Down", "R Trigger"}, {"Default  [\u25A0\u25A1\u25A1\u25A1\u25A1]", "+10\u00B0  [\u25A0\u25A0\u25A1\u25A1\u25A1]", "+15\u00B0  [\u25A0\u25A0\u25A0\u25A1\u25A1]", "+20\u00B0  [\u25A0\u25A0\u25A0\u25A0\u25A1]", "+25\u00B0  [\u25A0\u25A0\u25A0\u25A0\u25A0]", "Closest  [\u25C6\u25C6\u25A1\u25A1\u25A1]", "Closer  [\u25C6\u25A1\u25A1\u25A1\u25A1]"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Normal", "Inverted"}, {"Off (Vanilla)", "On (Always Full)"}, {"Unmuted", "Muted"}, {"Show", "Hidden"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "1.25x", "1.5x", "2x"}, {"Off", "Hold Z", "Hold D-Pad Up", "Hold Y", "Hold LB"}, {"Off", "On"}, {"Off", "On"}, {"Off", "2x", "3x"}, {"Off", "On"}, {"Off", "On"}, {"Default", "Closer", "Farther", "Farthest"}, {"Default", "Lower", "Higher", "Highest"}, {"Off", "On"}, {"Normal", "2x", "4x"}, {"Normal", "2x Longer", "4x Longer", "Never"}, {"Switch to Fox", "Keep Krystal"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}, {"Off", "On"}};
    final int[] curTab = new int[]{0};
    final android.app.Dialog dlg = new android.app.Dialog(this, android.R.style.Theme_Translucent_NoTitleBar_Fullscreen);
    FrameLayout root = new FrameLayout(this); root.setBackgroundColor(0x99020710); root.setOnClickListener(v -> dlg.dismiss()); LinearLayout card = new LinearLayout(this); card.setClickable(true); card.setOrientation(LinearLayout.VERTICAL); card.setBackground(pdaFrameBg(d)); card.setPadding(Math.round(20f*d), Math.round(14f*d), Math.round(20f*d), Math.round(14f*d));
    LinearLayout hdr = new LinearLayout(this); hdr.setOrientation(LinearLayout.HORIZONTAL); hdr.setGravity(Gravity.CENTER_VERTICAL);
    TextView title = new TextView(this); title.setText("EXTRA OPTIONS  //  PDA"); title.setTextColor(0xFF7DD3FC); title.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f); title.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
    TextView ver = new TextView(this); ver.setText(""); ver.setTextColor(0xFFFACC15); ver.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ver.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); TextView closeBtn = new TextView(this); closeBtn.setFocusable(false); closeBtn.setText("\u2715 CLOSE"); closeBtn.setTextColor(0xFFF87171); closeBtn.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); closeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); closeBtn.setPadding(Math.round(9f*d), Math.round(4f*d), Math.round(9f*d), Math.round(4f*d)); GradientDrawable cbg = new GradientDrawable(); cbg.setColor(0x663B0A14); cbg.setCornerRadius(4f*d); cbg.setStroke(Math.max(1, Math.round(d)), 0xFFF87171); closeBtn.setBackground(cbg); closeBtn.setOnClickListener(v -> dlg.dismiss()); hdr.addView(title); hdr.addView(ver); hdr.addView(closeBtn); card.addView(hdr);
    LinearLayout tabBar = new LinearLayout(this); tabBar.setOrientation(LinearLayout.HORIZONTAL); tabBar.setGravity(Gravity.CENTER_VERTICAL); LinearLayout.LayoutParams tbLp = new LinearLayout.LayoutParams(-1, -2); tbLp.topMargin = Math.round(8f*d); tbLp.bottomMargin = Math.round(8f*d);
    TextView lHint = new TextView(this); lHint.setText("[L]"); lHint.setTextColor(0xFF38BDF8); lHint.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); tabBar.addView(lHint); final android.widget.HorizontalScrollView tabScroll = new android.widget.HorizontalScrollView(this); tabScroll.setHorizontalScrollBarEnabled(false); tabScroll.setFillViewport(true); final LinearLayout tabStrip = new LinearLayout(this); tabStrip.setOrientation(LinearLayout.HORIZONTAL); tabScroll.addView(tabStrip, new FrameLayout.LayoutParams(-2, -2)); LinearLayout.LayoutParams tsLp = new LinearLayout.LayoutParams(0, -2, 1f); tsLp.leftMargin = Math.round(6f*d); tsLp.rightMargin = Math.round(6f*d); tabBar.addView(tabScroll, tsLp);
    final TextView[] tabViews = (TextView[]) java.lang.reflect.Array.newInstance(TextView.class, 6); final LinearLayout list = new LinearLayout(this); list.setOrientation(LinearLayout.VERTICAL); final Runnable[] rebuild = new Runnable[]{null};

    for (int t = 0; t < 6; t++) {
      final int ti = t; TextView tv = new TextView(this); tv.setText((String) java.lang.reflect.Array.get(tabs, t)); tv.setGravity(Gravity.CENTER); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
      tv.setPadding(Math.round(6f*d), Math.round(5f*d), Math.round(6f*d), Math.round(5f*d)); tv.setPadding(Math.round(12f*d), Math.round(6f*d), Math.round(12f*d), Math.round(6f*d)); tv.setSingleLine(true); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2); lp.leftMargin = Math.round(3f*d); lp.rightMargin = Math.round(3f*d);
      tv.setOnClickListener(v -> { java.lang.reflect.Array.setInt(curTab, 0, ti); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); }); java.lang.reflect.Array.set(tabViews, t, tv); tabStrip.addView(tv, lp);
    }
    TextView rHint = new TextView(this); rHint.setText("[R]"); rHint.setTextColor(0xFF38BDF8); rHint.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); rHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); tabBar.addView(rHint); card.addView(tabBar, tbLp);
    ScrollView sv = new ScrollView(this); sv.setFillViewport(true); sv.addView(list, new FrameLayout.LayoutParams(-1, -2)); card.addView(sv, new LinearLayout.LayoutParams(-1, 0, 1f));
    java.lang.reflect.Array.set(rebuild, 0, (Runnable) () -> {
      int ct = java.lang.reflect.Array.getInt(curTab, 0);
      for (int t = 0; t < 6; t++) { TextView tv = (TextView) java.lang.reflect.Array.get(tabViews, t); boolean act = (t == ct); tv.setTextColor(act ? 0xFF04101C : 0xFF93C5FD); GradientDrawable g = new GradientDrawable(); g.setColor(act ? 0xFF38BDF8 : 0x440B1F36); g.setCornerRadius(3f*d); g.setStroke(Math.max(1, Math.round(d)), act ? 0xFFFACC15 : 0x5538BDF8); tv.setBackground(g); if (act) { final TextView selTab = tv; tabScroll.post(() -> tabScroll.smoothScrollTo(Math.max(0, selTab.getLeft() - (tabScroll.getWidth() - selTab.getWidth()) / 2), 0)); } }
      list.removeAllViews();
      if (ct == 5) { long am = readAchMask(); int got = Long.bitCount(am & ((1L << ACH_NAMES.length) - 1)); TextView hd = new TextView(this); boolean cheatsOn = false; for (int ci : new int[]{13, 14, 16, 17, 18, 22, 23, 28, 33, 34, 35, 36, 37}) { if (java.lang.reflect.Array.getInt(amVals, ci) != 0) cheatsOn = true; } hd.setText(got + " / " + ACH_NAMES.length + " UNLOCKED" + (cheatsOn ? "   —   TRACKING PAUSED: cheats are on" : "")); hd.setTextColor(cheatsOn ? 0xFFF87171 : 0xFF7DD3FC); hd.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); hd.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f); hd.setPadding(0, 0, 0, Math.round(6f*d)); list.addView(hd);
        for (int k = 0; k < ACH_NAMES.length; k++) { boolean on = ((am >>> k) & 1L) != 0L; LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setBackground(amRowBg(d)); row.setPadding(Math.round(12f*d), Math.round(7f*d), Math.round(12f*d), Math.round(7f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(5f*d);
          TextView lk = new TextView(this); lk.setText(ACH_NAMES[k]); lk.setTextColor(on ? 0xFFE0F2FE : 0xFF64748B); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
          TextView st = new TextView(this); st.setText(on ? "★ UNLOCKED" : "LOCKED"); st.setTextColor(on ? 0xFFFACC15 : 0xFF475569); st.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); st.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
          row.addView(lk); row.addView(st); list.addView(row, rlp); if (k == 0) row.post(row::requestFocus); }
        return; }
      int[] idxs = (int[]) java.lang.reflect.Array.get(tabIdx, ct);
      for (int j = 0; j < java.lang.reflect.Array.getLength(idxs); j++) {
        final int idx = java.lang.reflect.Array.getInt(idxs, j); LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setFocusable(true); row.setFocusableInTouchMode(true); row.setClickable(true); row.setBackground(amRowBg(d));
        row.setPadding(Math.round(12f*d), Math.round(9f*d), Math.round(12f*d), Math.round(9f*d)); LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(-1, -2); rlp.bottomMargin = Math.round(6f*d);
        TextView lk = new TextView(this); lk.setText((String) java.lang.reflect.Array.get(labels, idx)); lk.setTextColor(0xFFE0F2FE); lk.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); lk.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f); lk.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1f));
        final TextView tv = new TextView(this); tv.setTextColor(0xFFFACC15); tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        String[] c0 = (String[]) java.lang.reflect.Array.get(choices, idx); if (idx == 0) { tv.setText("◂ " + (String) java.lang.reflect.Array.get(c0, java.lang.reflect.Array.getInt(amVals, 12)) + " ▸"); } else { tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c0, java.lang.reflect.Array.getInt(amVals, idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx)))) + " \u25B8"); }
        final java.util.function.IntConsumer step = delta -> {  String[] c = (String[]) java.lang.reflect.Array.get(choices, idx); int len = java.lang.reflect.Array.getLength(c); int next = (java.lang.reflect.Array.getInt(amVals, idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx))) + delta + len) % len; int saveIdx = (idx == 9 ? 0 : (idx == 0 ? 12 : (idx >= 12 ? (idx >= 25 ? idx + 3 : idx + 1) : idx))); if (saveIdx == 23 && next != 0) { showUnlockAllConfirm(() -> { java.lang.reflect.Array.setInt(amVals, 23, 1); tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c, 1) + " \u25B8"); getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("am_23", 1).apply(); writeAmethystCfg(); }); return; } java.lang.reflect.Array.setInt(amVals, saveIdx, next); tv.setText("\u25C2 " + (String) java.lang.reflect.Array.get(c, next) + " \u25B8"); getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit().putInt("am_" + saveIdx, next).apply(); writeAmethystCfg(); if (saveIdx == 12) { try { nativeSetKrystalSwap(next); } catch (Throwable ignored) {} } };
        row.setOnClickListener(v -> step.accept(1)); row.setOnKeyListener((v, kc, ev) -> { if (ev.getAction() == KeyEvent.ACTION_DOWN) { if (kc == KeyEvent.KEYCODE_DPAD_LEFT) { step.accept(-1); return true; } if (kc == KeyEvent.KEYCODE_DPAD_RIGHT) { step.accept(1); return true; } } return false; });
        row.addView(lk); row.addView(tv); list.addView(row, rlp); if (j == 0) row.post(row::requestFocus);
      }
    });
    ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run();
    TextView ftr = new TextView(this); ftr.setText("[L/R] Tab   [\u25C2/\u25B8 or A] Change   [X] Reset   [B] Close"); ftr.setTextColor(0xFF7DD3FC); ftr.setTypeface(Typeface.MONOSPACE, Typeface.BOLD); ftr.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f); ftr.setGravity(Gravity.CENTER); ftr.setPadding(0, Math.round(8f*d), 0, 0); card.addView(ftr);
    int maxW = Math.min(Math.round(500f*d), Math.round(getResources().getDisplayMetrics().widthPixels * 0.88f)); int maxH = Math.round(getResources().getDisplayMetrics().heightPixels * 0.84f);
    root.addView(card, new FrameLayout.LayoutParams(maxW, maxH, Gravity.CENTER)); dlg.setContentView(root, new ViewGroup.LayoutParams(-1, -1));
    dlg.setOnKeyListener((dIf, kc, ev) -> {
      if (ev.getAction() == KeyEvent.ACTION_DOWN) {
        if ((kc == KeyEvent.KEYCODE_DPAD_DOWN || kc == KeyEvent.KEYCODE_DPAD_UP) && list.getChildCount() > 0) {
          View cf = dlg.getCurrentFocus();
          if (cf == null || cf.getParent() != list) { list.getChildAt(0).requestFocus(); return true; }
        }
        if (kc == KeyEvent.KEYCODE_BUTTON_B || kc == KeyEvent.KEYCODE_BACK) { dlg.dismiss(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_L1) { java.lang.reflect.Array.setInt(curTab, 0, (java.lang.reflect.Array.getInt(curTab, 0) + 5) % 6); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_R1) { java.lang.reflect.Array.setInt(curTab, 0, (java.lang.reflect.Array.getInt(curTab, 0) + 1) % 6); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
        if (kc == KeyEvent.KEYCODE_BUTTON_X) { SharedPreferences.Editor ed = getSharedPreferences("foxhollow_pocket_prefs_v11", MODE_PRIVATE).edit(); for (int k = 0; k < 40; k++) { int dv = (k == 2) ? 1 : 0; java.lang.reflect.Array.setInt(amVals, k, dv); ed.putInt("am_" + k, dv); } try { nativeSetKrystalSwap(0); } catch (Throwable ignored) {} ed.apply(); writeAmethystCfg(); ((Runnable) java.lang.reflect.Array.get(rebuild, 0)).run(); return true; }
      } return false;
    });
    dlg.setOnShowListener(dIf -> { if (list.getChildCount() > 0) { View first = list.getChildAt(0); first.requestFocusFromTouch(); first.requestFocus(); } });
    dlg.setOnDismissListener(dIf -> applyGameEdgeToEdge20x9()); dlg.show(); applyGameEdgeToEdge20x9();
  }
}
