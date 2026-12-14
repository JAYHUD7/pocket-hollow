package dev.foxhollow.android;

import android.content.ContentValues;
import android.graphics.Bitmap;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.MediaStore;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.PixelCopy;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * Photo mode: the game is held still, the camera flies free, and the picture on screen (with the chosen look, without
 * any of these controls) is saved to the device gallery. The native side (camera.c) holds the game and moves the view;
 * this class is the screen, the controls and the saving.
 */
final class PhotoMode {
  static native void nativeSet(int on);
  static native int nativeState();
  static native void nativeInput(int which, float v);
  static native void nativeDrag(float dx, float dy);
  static native void nativeNudge(float strafe, float forward, float up);
  static native void nativeReset();
  static native void nativeFilter(int id);
  static native float nativeFov();

  // Must match fh_photo in the present shader.
  private static final String[] FILTERS = {"None", "Vivid", "Warm", "Cool", "Noir", "Sepia", "Faded Film", "Dramatic",
      "Pastel", "Handheld", "Remaster", "Glow", "Cinematic", "Golden Hour", "Toon", "Sketch", "CRT", "Pixel", "VHS",
      "Night Vision", "Clarity"};
  /** Filter Strength choices (GRAPHICS tab): 5% to 100% in steps of 5. */
  static final String[] STRENGTH_NAMES = new String[20];
  static { for (int i = 0; i < 20; i++) STRENGTH_NAMES[i] = (i + 1) * 5 + "%"; }
  /** The saved Filter Strength as a percent, always a multiple of 5 from 5 to 100 (70 until the player picks one). */
  static int strengthPct(android.content.SharedPreferences p) {
    return Math.max(1, Math.min(20, p.getInt("filter_pct", 70) / 5)) * 5;
  }
  /** The same list as the in-game Screen Filter setting shows it. */
  static final String[] FILTER_CHOICES = {"Off", "Vivid", "Warm", "Cool", "Noir", "Sepia", "Faded Film", "Dramatic",
      "Pastel", "Handheld", "Remaster", "Glow", "Cinematic", "Golden Hour", "Toon", "Sketch", "CRT", "Pixel", "VHS",
      "Night Vision", "Clarity"};
  private static final int STRAFE = 0, FORWARD = 1, UP = 2, LOOK_X = 3, LOOK_Y = 4, ZOOM = 5, TILT = 6;
  private static final int CYAN = 0xFF38BDF8, TEXT = 0xFFE0F2FE, AMBER = 0xFFFACC15;

  private final FoxhollowActivity act;
  private final Handler main = new Handler(Looper.getMainLooper());
  private final float d;
  private FrameLayout root;
  private View chrome;
  private TextView filterLabel, lensLabel, note;
  private View flash;
  private int filter;
  private boolean live, saving, uiHidden;
  private int hatX, hatY;
  private float keyUp, keyZoom, keyTilt;

  private PhotoMode(FoxhollowActivity a) {
    act = a;
    d = a.getResources().getDisplayMetrics().density;
  }

  /** Asks the game to hold. It refuses during cutscenes, menus and prompts; then nothing opens and the player is told. */
  static void start(final FoxhollowActivity a) {
    if (a.photo != null) return;
    final PhotoMode p = new PhotoMode(a);
    a.photo = p;
    try { nativeSet(1); } catch (Throwable t) { a.photo = null; return; }
    p.waitForGame(0);
  }

  private void waitForGame(final int tries) {
    int on = 0;
    try { on = nativeState(); } catch (Throwable ignored) {}
    if (on != 0) { open(); return; }
    if (tries >= 12) {
      try { nativeSet(0); } catch (Throwable ignored) {}
      act.photo = null;
      Toast.makeText(act, "Photo mode isn't available during cutscenes or menus", Toast.LENGTH_SHORT).show();
      return;
    }
    main.postDelayed(() -> waitForGame(tries + 1), 50);
  }

  boolean active() { return live; }

  // ---------------------------------------------------------------------------------------------------------- screen

  private void open() {
    live = true;
    // Start on the look the player already plays with, so opening photo mode does not change the picture.
    filter = Math.max(0, Math.min(FILTERS.length - 1, act.gfxPrefs().getInt("screen_filter", 0)));
    act.photoChrome(false);
    root = new FrameLayout(act);
    root.setOnTouchListener(this::touch);

    FrameLayout ui = new FrameLayout(act);
    chrome = ui;
    int m = dp(14);

    TextView title = label("●  PHOTO MODE", 11.5f, AMBER);
    title.setBackground(pill(0xCC06101C, 0xFF7C5E10, 6));
    title.setPadding(dp(11), dp(6), dp(11), dp(6));
    ui.addView(title, at(Gravity.TOP | Gravity.START, m, m, 0, 0));

    LinearLayout filterBar = new LinearLayout(act);
    filterBar.setGravity(Gravity.CENTER_VERTICAL);
    filterBar.setBackground(pill(0xCC06101C, CYAN, 8));
    TextView prev = label("◂", 16f, CYAN);
    prev.setPadding(dp(16), dp(7), dp(12), dp(7));
    prev.setOnClickListener(v -> stepFilter(-1));
    filterLabel = label("", 12f, TEXT);
    filterLabel.setGravity(Gravity.CENTER);
    filterLabel.setMinWidth(dp(170));
    TextView next = label("▸", 16f, CYAN);
    next.setPadding(dp(12), dp(7), dp(16), dp(7));
    next.setOnClickListener(v -> stepFilter(1));
    filterBar.addView(prev);
    filterBar.addView(filterLabel);
    filterBar.addView(next);
    ui.addView(filterBar, at(Gravity.TOP | Gravity.CENTER_HORIZONTAL, 0, m, 0, 0));

    lensLabel = label("", 11f, TEXT);
    lensLabel.setBackground(pill(0xCC06101C, 0xFF1E3A5F, 6));
    lensLabel.setPadding(dp(11), dp(6), dp(11), dp(6));
    ui.addView(lensLabel, at(Gravity.TOP | Gravity.END, 0, m, m, 0));

    // Right side: the shutter, with the small actions above it.
    LinearLayout side = new LinearLayout(act);
    side.setOrientation(LinearLayout.VERTICAL);
    side.setGravity(Gravity.CENTER_HORIZONTAL);
    side.addView(action("EXIT", "B", 0xFFF87171, this::exit), gap(0, 0, 0, 8));
    side.addView(action("RESET", "Y", CYAN, () -> { try { nativeReset(); } catch (Throwable ignored) {} }), gap(0, 0, 0, 8));
    side.addView(action("HIDE UI", "X", CYAN, () -> setUiHidden(true)), gap(0, 0, 0, 14));
    FrameLayout shutter = new FrameLayout(act);
    GradientDrawable ring = new GradientDrawable();
    ring.setShape(GradientDrawable.OVAL);
    ring.setColor(0x33FFFFFF);
    ring.setStroke(dp(3), 0xFFFFFFFF);
    shutter.setBackground(ring);
    View core = new View(act);
    GradientDrawable dot = new GradientDrawable();
    dot.setShape(GradientDrawable.OVAL);
    dot.setColor(0xFFFFFFFF);
    core.setBackground(dot);
    FrameLayout.LayoutParams cl = new FrameLayout.LayoutParams(dp(46), dp(46), Gravity.CENTER);
    shutter.addView(core, cl);
    shutter.setOnClickListener(v -> capture());
    side.addView(shutter, new LinearLayout.LayoutParams(dp(66), dp(66)));
    TextView aHint = label("A", 10f, TEXT);
    aHint.setGravity(Gravity.CENTER);
    side.addView(aHint, gap(0, 3, 0, 0));
    ui.addView(side, at(Gravity.BOTTOM | Gravity.END, 0, 0, m, m + dp(26)));

    // Left side: hold buttons for players without a controller.
    LinearLayout holds = new LinearLayout(act);
    holds.setOrientation(LinearLayout.VERTICAL);
    LinearLayout r1 = new LinearLayout(act), r2 = new LinearLayout(act), r3 = new LinearLayout(act);
    r1.addView(hold("UP", UP, 1f), gap(0, 0, 6, 6));
    r1.addView(hold("DOWN", UP, -1f), gap(0, 0, 0, 6));
    r2.addView(hold("ZOOM +", ZOOM, -1f), gap(0, 0, 6, 6));
    r2.addView(hold("ZOOM −", ZOOM, 1f), gap(0, 0, 0, 6));
    r3.addView(hold("TILT ◂", TILT, -1f), gap(0, 0, 6, 0));
    r3.addView(hold("TILT ▸", TILT, 1f), gap(0, 0, 0, 0));
    holds.addView(r1);
    holds.addView(r2);
    holds.addView(r3);
    ui.addView(holds, at(Gravity.BOTTOM | Gravity.START, m, 0, 0, m + dp(26)));

    TextView hints = label(hasController()
        ? "L-STICK MOVE    R-STICK LOOK    L2 / R2 DOWN / UP    L1 / R1 ZOOM    D-PAD ◂▸ FILTER    D-PAD ▴▾ TILT"
        : "DRAG LOOK    TWO FINGERS MOVE    PINCH FORWARD / BACK", 9.5f, 0xFFBAE6FD);
    hints.setGravity(Gravity.CENTER);
    hints.setShadowLayer(dp(3), 0, 0, 0xFF000000);
    ui.addView(hints, at(Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL, 0, 0, 0, dp(8)));

    note = label("", 11f, 0xFF4ADE80);
    note.setBackground(pill(0xE606101C, 0xFF166534, 6));
    note.setPadding(dp(12), dp(6), dp(12), dp(6));
    note.setAlpha(0f);
    FrameLayout.LayoutParams nl = at(Gravity.TOP | Gravity.CENTER_HORIZONTAL, 0, m + dp(46), 0, 0);

    flash = new View(act);
    flash.setBackgroundColor(0xFFFFFFFF);
    flash.setAlpha(0f);

    root.addView(ui, new FrameLayout.LayoutParams(-1, -1));
    root.addView(note, nl);
    root.addView(flash, new FrameLayout.LayoutParams(-1, -1));
    act.addContentView(root, new ViewGroup.LayoutParams(-1, -1));
    root.setAlpha(0f);
    root.animate().alpha(1f).setDuration(160).start();
    showFilter();
    tick();
  }

  private void tick() {
    if (!live) return;
    int on = 1;
    try {
      on = nativeState();
      lensLabel.setText(String.format(Locale.US, "LENS  %d°", Math.round(nativeFov())));
    } catch (Throwable ignored) {}
    if (on == 0) { exit(); return; }  // the game let go by itself (it should not, but never strand the player here)
    main.postDelayed(this::tick, 120);
  }

  void exit() {
    if (!live) { act.photo = null; return; }
    live = false;
    try { nativeFilter(-1); nativeSet(0); } catch (Throwable ignored) {}
    final View r = root;
    if (r != null) r.animate().alpha(0f).setDuration(120).withEndAction(() -> {
      if (r.getParent() instanceof ViewGroup) ((ViewGroup) r.getParent()).removeView(r);
    }).start();
    act.photoChrome(true);
    act.photo = null;
  }

  private void setUiHidden(boolean hidden) {
    uiHidden = hidden;
    chrome.animate().alpha(hidden ? 0f : 1f).setDuration(140).start();
    chrome.setVisibility(View.VISIBLE);
    if (hidden) main.postDelayed(() -> { if (uiHidden && live) chrome.setVisibility(View.INVISIBLE); }, 150);
  }

  private void stepFilter(int by) {
    // Skip the one Filter 2 holds: the same filter is never applied twice.
    final int held = act.gfxPrefs().getInt("screen_filter2", 0);
    do { filter = (filter + by + FILTERS.length) % FILTERS.length; } while (filter != 0 && filter == held);
    showFilter();
  }

  private void showFilter() {
    filterLabel.setText("FILTER  ·  " + FILTERS[filter].toUpperCase(Locale.US));
    try { nativeFilter(filter); } catch (Throwable ignored) {}
  }

  private void say(String text, int color) {
    note.setText(text);
    note.setTextColor(color);
    note.animate().cancel();
    note.setAlpha(1f);
    note.animate().alpha(0f).setStartDelay(1700).setDuration(350).start();
  }

  // -------------------------------------------------------------------------------------------------------- controls

  /** Controller buttons. Every one is taken while photo mode is up, so the game and the PDA menu never see them. */
  boolean key(KeyEvent e) {
    if (act.photo != this) return false;
    int kc = e.getKeyCode();
    boolean pad = KeyEvent.isGamepadButton(kc) || kc == KeyEvent.KEYCODE_BACK
        || (kc >= KeyEvent.KEYCODE_DPAD_UP && kc <= KeyEvent.KEYCODE_DPAD_CENTER);
    if (!pad) return false;
    if (!live) return true;  // still waiting for the game to hold
    boolean down = e.getAction() == KeyEvent.ACTION_DOWN, first = down && e.getRepeatCount() == 0;
    switch (kc) {
      case KeyEvent.KEYCODE_BUTTON_A: if (first) capture(); break;
      case KeyEvent.KEYCODE_BUTTON_B: case KeyEvent.KEYCODE_BACK: if (first) { if (uiHidden) setUiHidden(false); else exit(); } break;
      case KeyEvent.KEYCODE_BUTTON_X: if (first) setUiHidden(!uiHidden); break;
      case KeyEvent.KEYCODE_BUTTON_Y: if (first) try { nativeReset(); } catch (Throwable ignored) {} break;
      case KeyEvent.KEYCODE_DPAD_LEFT: if (first) stepFilter(-1); break;
      case KeyEvent.KEYCODE_DPAD_RIGHT: if (first) stepFilter(1); break;
      case KeyEvent.KEYCODE_DPAD_UP: keyTilt = down ? -1f : 0f; send(TILT, keyTilt); break;
      case KeyEvent.KEYCODE_DPAD_DOWN: keyTilt = down ? 1f : 0f; send(TILT, keyTilt); break;
      case KeyEvent.KEYCODE_BUTTON_R1: keyZoom = down ? -1f : 0f; send(ZOOM, keyZoom); break;
      case KeyEvent.KEYCODE_BUTTON_L1: keyZoom = down ? 1f : 0f; send(ZOOM, keyZoom); break;
      case KeyEvent.KEYCODE_BUTTON_R2: keyUp = down ? 1f : 0f; send(UP, keyUp); break;
      case KeyEvent.KEYCODE_BUTTON_L2: keyUp = down ? -1f : 0f; send(UP, keyUp); break;
      default: break;
    }
    return true;
  }

  /** Sticks, triggers and the D-pad hat. */
  boolean motion(MotionEvent e) {
    if (act.photo != this) return false;
    if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) return false;
    if (!live || e.getActionMasked() != MotionEvent.ACTION_MOVE) return true;
    send(STRAFE, dead(e.getAxisValue(MotionEvent.AXIS_X)));
    send(FORWARD, -dead(e.getAxisValue(MotionEvent.AXIS_Y)));
    float rx = e.getAxisValue(MotionEvent.AXIS_Z), ry = e.getAxisValue(MotionEvent.AXIS_RZ);
    if (rx == 0f && ry == 0f) { rx = e.getAxisValue(MotionEvent.AXIS_RX); ry = e.getAxisValue(MotionEvent.AXIS_RY); }
    send(LOOK_X, dead(rx));
    send(LOOK_Y, -dead(ry));
    float lt = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE));
    float rt = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS));
    float trig = dead(rt) - dead(lt);
    send(UP, trig != 0f ? trig : keyUp);
    int hx = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_X)), hy = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_Y));
    if (hx != hatX) { hatX = hx; if (hx != 0) stepFilter(hx); }
    if (hy != hatY) { hatY = hy; send(TILT, hy != 0 ? hy : keyTilt); }
    return true;
  }

  private static float dead(float v) {
    float a = Math.abs(v);
    if (a < 0.16f) return 0f;
    float o = (a - 0.16f) / 0.84f;
    return Math.copySign(o * o * 0.6f + o * 0.4f, v);  // gentle near the centre for fine framing
  }

  private static void send(int which, float v) {
    try { nativeInput(which, v); } catch (Throwable ignored) {}
  }

  private float lastX, lastY, lastSpan;
  private int fingers;
  private boolean moved;

  /** One finger looks around; two fingers slide the camera, and pinching moves it forward and back. */
  private boolean touch(View v, MotionEvent e) {
    if (!live) return true;
    int n = e.getPointerCount(), a = e.getActionMasked();
    if (a == MotionEvent.ACTION_POINTER_UP) n--;
    float cx = 0, cy = 0;
    int skip = a == MotionEvent.ACTION_POINTER_UP ? e.getActionIndex() : -1, used = 0;
    for (int i = 0; i < e.getPointerCount(); i++) if (i != skip) { cx += e.getX(i); cy += e.getY(i); used++; }
    if (used > 0) { cx /= used; cy /= used; }
    float span = 0f;
    if (used >= 2) {
      int i0 = skip == 0 ? 1 : 0, i1 = -1;
      for (int i = i0 + 1; i < e.getPointerCount(); i++) if (i != skip) { i1 = i; break; }
      if (i1 > 0) span = (float) Math.hypot(e.getX(i0) - e.getX(i1), e.getY(i0) - e.getY(i1));
    }
    float w = Math.max(1, v.getWidth());
    switch (a) {
      case MotionEvent.ACTION_DOWN: moved = false; // fall through
      case MotionEvent.ACTION_POINTER_DOWN: case MotionEvent.ACTION_POINTER_UP:
        lastX = cx; lastY = cy; lastSpan = span; fingers = used; break;
      case MotionEvent.ACTION_MOVE:
        if (used != fingers) { lastX = cx; lastY = cy; lastSpan = span; fingers = used; break; }
        float dx = (cx - lastX) / w, dy = (cy - lastY) / w;
        if (Math.abs(cx - lastX) + Math.abs(cy - lastY) > dp(3)) moved = true;
        try {
          if (used == 1) nativeDrag(-dx * 46f, dy * 46f);          // a full-width drag is roughly a quarter turn
          else {
            float push = lastSpan > 0f && span > 0f ? (span - lastSpan) / w : 0f;
            nativeNudge(-dx * 260f, push * 420f, dy * 260f);
          }
        } catch (Throwable ignored) {}
        lastX = cx; lastY = cy; lastSpan = span; break;
      case MotionEvent.ACTION_UP:
        if (!moved && uiHidden) setUiHidden(false);  // a tap brings the controls back
        fingers = 0; break;
      default: fingers = 0; break;
    }
    return true;
  }

  // ---------------------------------------------------------------------------------------------------------- saving

  private void capture() {
    if (saving || !live) return;
    final SurfaceView sv = act.gameSurface();
    if (sv == null || Build.VERSION.SDK_INT < 24) { say("Can't take a picture on this device", 0xFFF87171); return; }
    Rect r = sv.getHolder().getSurfaceFrame();
    int w = r.width() > 0 ? r.width() : sv.getWidth(), h = r.height() > 0 ? r.height() : sv.getHeight();
    if (w <= 0 || h <= 0) return;
    saving = true;
    final Bitmap bmp;
    try { bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); } catch (Throwable t) { saving = false; return; }
    flash.animate().cancel();
    flash.setAlpha(0.85f);
    flash.animate().alpha(0f).setDuration(260).start();
    try {
      // Only the game's own surface is copied, so none of these controls can end up in the picture.
      PixelCopy.request(sv, bmp, result -> {
        if (result != PixelCopy.SUCCESS) { saving = false; say("Couldn't take the picture", 0xFFF87171); return; }
        new Thread(() -> {
          final String where = save(bmp);
          bmp.recycle();
          main.post(() -> {
            saving = false;
            if (!live) { if (where != null) Toast.makeText(act, "Saved to " + where, Toast.LENGTH_SHORT).show(); return; }
            if (where != null) say("SAVED  ·  " + where, 0xFF4ADE80); else say("Couldn't save the picture", 0xFFF87171);
          });
        }, "fh-photo-save").start();
      }, main);
    } catch (Throwable t) { saving = false; say("Couldn't take the picture", 0xFFF87171); }
  }

  /** Writes the PNG into Pictures/Pocket-Hollow so it shows up in the gallery. Returns where it went, or null. */
  private String save(Bitmap bmp) {
    String name = "Pocket-Hollow_" + new SimpleDateFormat("yyyyMMdd_HHmmss_SSS", Locale.US).format(new Date()) + ".png";
    try {
      if (Build.VERSION.SDK_INT >= 29) {
        ContentValues cv = new ContentValues();
        cv.put(MediaStore.Images.Media.DISPLAY_NAME, name);
        cv.put(MediaStore.Images.Media.MIME_TYPE, "image/png");
        cv.put(MediaStore.Images.Media.RELATIVE_PATH, Environment.DIRECTORY_PICTURES + "/Pocket-Hollow");
        cv.put(MediaStore.Images.Media.IS_PENDING, 1);
        Uri uri = act.getContentResolver().insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, cv);
        if (uri == null) return null;
        boolean ok;
        try (OutputStream out = act.getContentResolver().openOutputStream(uri)) {
          ok = out != null && bmp.compress(Bitmap.CompressFormat.PNG, 100, out);
        }
        if (!ok) { act.getContentResolver().delete(uri, null, null); return null; }
        cv.clear();
        cv.put(MediaStore.Images.Media.IS_PENDING, 0);
        act.getContentResolver().update(uri, cv, null, null);
      } else {
        File dir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES), "Pocket-Hollow");
        if (!dir.isDirectory() && !dir.mkdirs()) return null;
        File f = new File(dir, name);
        try (FileOutputStream out = new FileOutputStream(f)) {
          if (!bmp.compress(Bitmap.CompressFormat.PNG, 100, out)) return null;
        }
        android.media.MediaScannerConnection.scanFile(act, new String[]{f.getAbsolutePath()}, new String[]{"image/png"}, null);
      }
      return "Pictures/Pocket-Hollow";
    } catch (Throwable t) {
      return null;
    }
  }

  // --------------------------------------------------------------------------------------------------------- widgets

  private int dp(float v) { return Math.round(v * d); }

  private TextView label(String text, float sp, int color) {
    TextView t = new TextView(act);
    t.setText(text);
    t.setTextColor(color);
    t.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
    t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
    t.setLetterSpacing(0.06f);
    return t;
  }

  private GradientDrawable pill(int fill, int stroke, float radiusDp) {
    GradientDrawable g = new GradientDrawable();
    g.setColor(fill);
    g.setCornerRadius(radiusDp * d);
    g.setStroke(Math.max(1, dp(1.2f)), stroke);
    return g;
  }

  private TextView action(String text, String button, int color, final Runnable run) {
    TextView t = label(text + "  [" + button + "]", 10.5f, color);
    t.setGravity(Gravity.CENTER);
    t.setBackground(pill(0xCC06101C, color, 6));
    t.setPadding(dp(10), dp(7), dp(10), dp(7));
    t.setMinWidth(dp(104));
    t.setOnClickListener(v -> run.run());
    return t;
  }

  private TextView hold(String text, final int which, final float value) {
    final TextView t = label(text, 10.5f, CYAN);
    t.setGravity(Gravity.CENTER);
    t.setBackground(pill(0xCC06101C, 0xFF1E3A5F, 6));
    t.setPadding(dp(8), dp(8), dp(8), dp(8));
    t.setMinWidth(dp(74));
    t.setOnTouchListener((v, e) -> {
      int a = e.getActionMasked();
      if (a == MotionEvent.ACTION_DOWN) { send(which, value); t.setBackground(pill(0xE60B2A44, CYAN, 6)); }
      else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) { send(which, 0f); t.setBackground(pill(0xCC06101C, 0xFF1E3A5F, 6)); }
      return true;
    });
    return t;
  }

  private FrameLayout.LayoutParams at(int gravity, int l, int t, int r, int b) {
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, gravity);
    lp.setMargins(l, t, r, b);
    return lp;
  }

  private LinearLayout.LayoutParams gap(int l, int t, int r, int b) {
    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2);
    lp.setMargins(dp(l), dp(t), dp(r), dp(b));
    return lp;
  }

  private static boolean hasController() {
    for (int id : InputDevice.getDeviceIds()) {
      InputDevice dev = InputDevice.getDevice(id);
      if (dev != null && !dev.isVirtual() && (dev.getSources() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD) return true;
    }
    return false;
  }
}
