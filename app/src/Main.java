package dev.recomp.lar;
import android.app.Activity; import android.content.Context; import android.content.Intent; import android.graphics.*; import android.os.*; import android.view.*; import android.widget.FrameLayout; import android.widget.LinearLayout; import android.widget.Toast; import java.util.List;
/** Shows the game's picture and passes controller and touch input to the native side. */
public class Main extends Activity implements SurfaceHolder.Callback {
  static native void start(String game, String user, String work, int w, int h, int secs, int press, int shot, boolean sound);
  static native void surface(Surface s);
  static native void pad(int player, boolean on, int buttons, int lt, int rt, int lx, int ly, int rx, int ry);
  static native long rumble();              // waits until the game changes a controller's motors: player << 32 | strong << 16 | weak
  static native String stats();
  static native String achievement();   // name of a newly unlocked achievement, or empty
  static native void size(int w, int h);   // changes the picture size of the running game
  static native void tune(int fps, int saver, int rate);   // frames a second, processor saves power, surface detail
  static native void light(int coarse);    // 1: light and shadow for every second pixel
  static native void driver(String appLibs, String folder, String library);   // before start: another graphics driver
  static native int frames();              // pictures shown so far
  static native void hud(boolean on);      // displays and texts at the screen's full size while the world is drawn smaller
  static native void sharp(boolean on);    // enlarges a smaller picture with the upscaler
  static native void trim();               // gives unused memory back
  static native void note(String s);       // a line in the log
  static native void leave(String why);    // ends the game after a save in progress is finished; does not return
  static { System.loadLibrary("lar"); }
  static boolean started; Pad view; SurfaceView surf; final Handler tick = new Handler(Looper.getMainLooper()); boolean debug; String info = "";
  final Runnable poll = new Runnable() { public void run() { String a = achievement(); if (!a.isEmpty()) pop(a); if (trying && frames() > 120) { trying = false; Options.prefs(Main.this).edit().putBoolean("driverTry", false).apply(); } if (debug) { info = stats(); view.invalidate(); } watchMemory(); watchPower(); tick.postDelayed(this, 500); } };
  @Override protected void onCreate(Bundle b) { super.onCreate(b);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
    FrameLayout f = new FrameLayout(this); SurfaceView s = surf = new SurfaceView(this); s.getHolder().addCallback(this); f.addView(s); f.addView(view = new Pad(this)); setContentView(f); im = getSystemService(android.hardware.input.InputManager.class); im.registerInputDeviceListener(plugged, tick); front = this; debug = getPreferences(0).getBoolean("debug", true); tick.post(poll);
    Home.playing = true; Options.test = false; if (getIntent().getIntExtra("secs", 0) > 0) try { Options.startTest(this); } catch (java.io.IOException e) { throw new java.io.UncheckedIOException("no copy of the saves, so no test", e); }
    try { Achievements a = new Achievements(new java.io.File(getExternalFilesDir(null), Options.dir())); a.offline(); for (Achievements.Item i : a.items) { names.put(i.id, i.title); known.put(i.id, i); } } catch (Exception e) { android.util.Log.w("lar", "achievement titles", e); }
    if (!started) { started = true; Intent i = getIntent(); java.io.File d = getExternalFilesDir(null); java.io.File g = new java.io.File(d, "game"); opt = new Options(this); fakeHeat = i.getIntExtra("hot", 0); if (Options.test && i.hasExtra("cfg")) try { opt.set(i.getStringExtra("cfg").split("[=,]")); } catch (Exception e) { note("test settings failed: " + e); } if (i.hasExtra("sharp")) opt.on("sharp", i.getBooleanExtra("sharp", true)); if (i.hasExtra("hud")) opt.on("hud", i.getBooleanExtra("hud", true)); if (i.hasExtra("fps")) opt.num("fps", i.getIntExtra("fps", 60), true); if (i.hasExtra("rate")) opt.num("rate", i.getIntExtra("rate", 0), true); if (i.hasExtra("cool")) opt.on("cool", i.getBooleanExtra("cool", true)); if (i.hasExtra("aim")) opt.num("aim", i.getIntExtra("aim", 90), true); if (i.hasExtra("fill")) opt.on("fill", i.getBooleanExtra("fill", true)); int lm = i.getIntExtra("lowmem", 0); if (lm > 0) fakeLow = android.os.SystemClock.elapsedRealtime() + lm * 1000L; now = i.getIntExtra("res", opt.height()); int[] z = Options.size(this, now); opt.start(z[0], z[1]); try (java.io.InputStream a = getAssets().open("recipes.bin")) { java.nio.file.Files.copy(a, new java.io.File(mk(d, "work"), "recipes0.bin").toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING); } catch (java.io.IOException e) { }
      // Another graphics driver, if one is chosen. It is marked as "being tried" until the game has shown pictures: a driver that crashes the game is then switched off at the next start.
      { android.content.SharedPreferences p = Options.prefs(this); String id = i.hasExtra("driver") ? i.getStringExtra("driver") : p.getString("driver", ""); Drivers.Info dr = Drivers.find(this, id); if (dr != null && p.getBoolean("driverTry", false)) { p.edit().putString("driver", "").putBoolean("driverTry", false).putString("driverFailed", dr.title()).commit(); say("The graphics driver \"" + dr.title() + "\" did not start last time. The phone's own driver is used again."); dr = null; }
        if (dr != null) { p.edit().putBoolean("driverTry", true).commit(); trying = true; driver(getApplicationInfo().nativeLibraryDir, dr.dir.getPath() + "/", dr.lib); note("graphics driver chosen: " + dr.title()); } }
      start(g.isDirectory() ? g.getPath() : "/data/local/tmp/lar/game", mk(d, Options.dir()), mk(d, "work"), z[0], z[1], i.getIntExtra("secs", 0), i.getIntExtra("press", 0), i.getIntExtra("shot", 0), !i.getBooleanExtra("mute", false)); shakeThread(); }
    scan(false); }
  static String mk(java.io.File d, String n) { java.io.File f = new java.io.File(d, n); f.mkdirs(); return f.getPath(); }
  @Override public void onWindowFocusChanged(boolean on) { super.onWindowFocusChanged(on); if (!on) letGo(); else { WindowInsetsController c = getWindow().getInsetsController(); if (c != null) { c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); c.hide(WindowInsets.Type.systemBars()); } } }
  @Override protected void onDestroy() { super.onDestroy(); im.unregisterInputDeviceListener(plugged); if (front == this) front = null; if (isFinishing()) leave(null); }
  @Override public void surfaceCreated(SurfaceHolder h) { told = 0; }
  @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int t) { surface(h.getSurface()); }
  @Override public void surfaceDestroyed(SurfaceHolder h) { surface(null); }

  // ---- controllers. Each one gets a player number when it connects; the touch controls and a keyboard always belong to player 1
  static class Joy { int dev = -1, keys, hat, klt, krt; float lt, rt, lx, ly, rx, ry; void clear() { keys = hat = klt = krt = 0; lt = rt = lx = ly = rx = ry = 0; } }
  final Joy[] joy = {new Joy(), new Joy(), new Joy(), new Joy()}; android.hardware.input.InputManager im;
  final android.hardware.input.InputManager.InputDeviceListener plugged = new android.hardware.input.InputManager.InputDeviceListener() { public void onInputDeviceAdded(int id) { scan(true); } public void onInputDeviceChanged(int id) { scan(true); } public void onInputDeviceRemoved(int id) { scan(true); } };
  /** A real game controller has sticks. Some phones report their own keys as a gamepad; those do not count. */
  static boolean isPad(InputDevice d) { return d != null && !d.isVirtual() && d.supportsSource(InputDevice.SOURCE_JOYSTICK) && d.getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) != null && d.getMotionRange(MotionEvent.AXIS_Y, InputDevice.SOURCE_JOYSTICK) != null; }
  boolean anyPad() { for (Joy j : joy) if (j.dev >= 0) return true; return false; }
  void scan(boolean tell) { boolean had = anyPad();
    for (int i = 0; i < 4; i++) if (joy[i].dev >= 0 && !isPad(InputDevice.getDevice(joy[i].dev))) { joy[i].dev = -1; joy[i].clear(); send(i); note("controller " + (i + 1) + " gone"); if (tell) say("Controller " + (i + 1) + " disconnected"); }
    for (int id : InputDevice.getDeviceIds()) { InputDevice d = InputDevice.getDevice(id); if (!isPad(d)) continue; int free = -1; boolean known = false; for (int i = 3; i >= 0; i--) { known |= joy[i].dev == id; if (joy[i].dev < 0) free = i; } if (known || free < 0) continue; joy[free].dev = id; joy[free].clear(); send(free); note("controller " + (free + 1) + ": " + d.getName()); if (tell) say("Controller " + (free + 1) + " connected"); }
    if (had != anyPad()) view.show(had); }
  int who(InputEvent e) { for (int i = 0; i < 4; i++) if (joy[i].dev >= 0 && joy[i].dev == e.getDeviceId()) return i; return 0; }
  void send(int i) { Joy j = joy[i]; if (i > 0) { pad(i, j.dev >= 0, j.keys | j.hat, Math.max((int) (j.lt * 255), j.klt), Math.max((int) (j.rt * 255), j.krt), ax(j.lx, 0), -ax(j.ly, 0), ax(j.rx, 0), -ax(j.ry, 0)); return; }
    pad(0, true, j.keys | j.hat | view.keys, Math.max(Math.max((int) (j.lt * 255), j.klt), view.lt), Math.max(Math.max((int) (j.rt * 255), j.krt), view.rt), ax(j.lx, view.lx), -ax(j.ly, view.ly), ax(j.rx, view.rx), -ax(j.ry, view.ry)); }
  static int ax(float a, float b) { return (int) (Math.max(-1, Math.min(1, a + b)) * 32767); }
  static int bit(int k) { switch (k) { case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_SPACE: return 0x1000; case KeyEvent.KEYCODE_BUTTON_B: return 0x2000; case KeyEvent.KEYCODE_BUTTON_X: return 0x4000; case KeyEvent.KEYCODE_BUTTON_Y: return 0x8000; case KeyEvent.KEYCODE_BUTTON_L1: return 0x100; case KeyEvent.KEYCODE_BUTTON_R1: return 0x200; case KeyEvent.KEYCODE_BUTTON_THUMBL: return 0x40; case KeyEvent.KEYCODE_BUTTON_THUMBR: return 0x80; case KeyEvent.KEYCODE_BUTTON_START: case KeyEvent.KEYCODE_ENTER: return 0x10; case KeyEvent.KEYCODE_BUTTON_SELECT: return 0x20; case KeyEvent.KEYCODE_DPAD_UP: return 1; case KeyEvent.KEYCODE_DPAD_DOWN: return 2; case KeyEvent.KEYCODE_DPAD_LEFT: return 4; case KeyEvent.KEYCODE_DPAD_RIGHT: return 8; } return 0; }
  @Override public boolean dispatchKeyEvent(KeyEvent e) { int k = e.getKeyCode(), i = who(e); Joy j = joy[i]; boolean d = e.getAction() == KeyEvent.ACTION_DOWN; if (k == KeyEvent.KEYCODE_BUTTON_L2) j.klt = d ? 255 : 0; else if (k == KeyEvent.KEYCODE_BUTTON_R2) j.krt = d ? 255 : 0; else { int b = bit(k); if (b == 0) return super.dispatchKeyEvent(e); j.keys = d ? j.keys | b : j.keys & ~b; } if (j.dev >= 0) view.show(false); send(i); return true; }
  /** Sticks never rest at exactly zero. The dead zone is round, so that slow diagonal movement stays even. */
  static boolean rest(float x, float y) { return x * x + y * y < .01f; }
  @Override public boolean dispatchGenericMotionEvent(MotionEvent e) { if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) return super.dispatchGenericMotionEvent(e);
    int i = who(e); Joy j = joy[i]; InputDevice d = e.getDevice(); boolean old = d != null && d.getMotionRange(MotionEvent.AXIS_Z) == null && d.getMotionRange(MotionEvent.AXIS_RX) != null;   // a few controllers report the right stick on other axes
    j.lx = e.getAxisValue(MotionEvent.AXIS_X); j.ly = e.getAxisValue(MotionEvent.AXIS_Y); if (rest(j.lx, j.ly)) j.lx = j.ly = 0; j.rx = e.getAxisValue(old ? MotionEvent.AXIS_RX : MotionEvent.AXIS_Z); j.ry = e.getAxisValue(old ? MotionEvent.AXIS_RY : MotionEvent.AXIS_RZ); if (rest(j.rx, j.ry)) j.rx = j.ry = 0; j.lt = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE)); j.rt = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS));
    float hx = e.getAxisValue(MotionEvent.AXIS_HAT_X), hy = e.getAxisValue(MotionEvent.AXIS_HAT_Y); j.hat = (hy < -.5 ? 1 : hy > .5 ? 2 : 0) | (hx < -.5 ? 4 : hx > .5 ? 8 : 0); if (j.dev >= 0 && (j.hat != 0 || j.lx != 0 || j.ly != 0 || j.rx != 0 || j.ry != 0 || j.lt > .1f || j.rt > .1f)) view.show(false); send(i); return true; }
  /** Nothing stays pressed or keeps shaking while another app is in front. */
  void letGo() { for (int i = 0; i < 4; i++) { joy[i].clear(); if (i == 0) view.drop(); send(i); shake(i, 0, 0); } }
  static Main front;
  static void shakeThread() { Thread t = new Thread(() -> { for (;;) { long v = rumble(); Main m = front; if (m != null) m.tick.post(() -> { if (m.hasWindowFocus() || (v & 0xffffffffL) == 0) m.shake((int) (v >> 32), (int) (v >> 16) & 0xffff, (int) v & 0xffff); }); } }, "rumble"); t.setDaemon(true); t.start(); }
  /** The game sets a strong and a weak motor and expects them to run until it says otherwise. */
  void shake(int i, int strong, int weak) { InputDevice d = joy[i].dev < 0 ? null : InputDevice.getDevice(joy[i].dev); if (d == null) return; int a = strong >> 8, b = weak >> 8; try {
    if (Build.VERSION.SDK_INT >= 31) { VibratorManager m = d.getVibratorManager(); int[] ids = m.getVibratorIds(); if (ids.length == 0) return; if (ids.length > 1) { if (a + b == 0) { m.cancel(); return; } CombinedVibration.ParallelCombination c = CombinedVibration.startParallel(); if (a > 0) c.addVibrator(ids[0], hum(a)); if (b > 0) c.addVibrator(ids[1], hum(b)); m.vibrate(c.combine()); return; } }
    Vibrator v = d.getVibrator(); if (!v.hasVibrator()) return; if (a + b == 0) v.cancel(); else v.vibrate(hum(Math.max(a, b))); } catch (RuntimeException e) { note("rumble: " + e); } }
  static VibrationEffect hum(int a) { return VibrationEffect.createWaveform(new long[]{1000}, new int[]{Math.min(255, Math.max(1, a))}, 0); }

  final java.util.Map<String, String> names = new java.util.HashMap<>();
  String named(String id) { String n = names.get(id); return n == null || n.isEmpty() ? id.replace('_', ' ') : n; }
  // ---- an unlocked achievement slides in at the bottom right, stays five seconds and slides out; several wait for their turn. Touches go through it to the game
  final java.util.Map<String, Achievements.Item> known = new java.util.HashMap<>(); final java.util.ArrayDeque<String> pops = new java.util.ArrayDeque<>(); View popView; Pics pics;
  int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density); }
  void pop(String id) { pops.add(id); if (popView == null) nextPop(); }
  void nextPop() { String id = pops.poll(); if (id == null) return; Achievements.Item it = known.get(id); if (pics == null) pics = new Pics(getCacheDir()); LinearLayout box = new LinearLayout(this); box.setGravity(Gravity.CENTER_VERTICAL); box.setPadding(dp(10), dp(10), dp(14), dp(10)); android.graphics.drawable.GradientDrawable bg = new android.graphics.drawable.GradientDrawable(android.graphics.drawable.GradientDrawable.Orientation.TOP_BOTTOM, new int[]{0xf22a3f5a, 0xf2171d25}); bg.setCornerRadius(dp(6)); bg.setStroke(dp(1), 0xff3d6c8e); box.setBackground(bg); box.setElevation(dp(8));
    android.widget.ImageView ic = new android.widget.ImageView(this); ic.setBackgroundColor(0xff0e141b); ic.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP); Pics.round(ic, dp(4)); box.addView(ic, new LinearLayout.LayoutParams(dp(56), dp(56))); if (it != null && !it.icon.isEmpty()) pics.into(ic, Pics.ICON + it.icon, 128);
    LinearLayout tx = new LinearLayout(this); tx.setOrientation(LinearLayout.VERTICAL); tx.setPadding(dp(12), 0, 0, 0); box.addView(tx, new LinearLayout.LayoutParams(dp(220), -2)); String[] lines = {"Achievement unlocked", it == null || it.title.isEmpty() ? id : it.title, it == null ? "" : it.text}; int[] size = {11, 15, 12}, color = {0xff66c0f4, 0xffffffff, 0xffb8c6d1};
    for (int k = 0; k < 3; k++) { if (lines[k].isEmpty()) continue; android.widget.TextView t = new android.widget.TextView(this); t.setText(lines[k]); t.setTextSize(size[k]); t.setTextColor(color[k]); t.setMaxLines(k == 2 ? 2 : 1); t.setEllipsize(android.text.TextUtils.TruncateAt.END); if (k == 1) t.setTypeface(android.graphics.Typeface.DEFAULT_BOLD); tx.addView(t); }
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.END); lp.rightMargin = dp(18); lp.bottomMargin = dp(14); FrameLayout root = (FrameLayout) view.getParent(); root.addView(box, lp); popView = box; float down = dp(110); box.setTranslationY(down); box.setAlpha(0);
    box.animate().translationY(0).alpha(1).setDuration(350).setInterpolator(new android.view.animation.DecelerateInterpolator()).withEndAction(() -> tick.postDelayed(() -> box.animate().translationY(down).alpha(0).setDuration(350).setInterpolator(new android.view.animation.AccelerateInterpolator()).withEndAction(() -> { root.removeView(box); popView = null; nextPop(); }), 5000)); }
  void say(String s) { Toast.makeText(this, s, Toast.LENGTH_LONG).show(); }
  // ---- picture size: changes while the game runs
  boolean trying;   // a graphics driver other than the phone's is in use and has not yet shown that it works
  Options opt; int now;   // height in use now; lower than the chosen one after the memory watch stepped in
  final Runnable tidy = Main::trim, resize = () -> { int[] z = Options.size(this, now); size(z[0], z[1]); tidyLater(); };
  void tidyLater() { tick.removeCallbacks(tidy); tick.postDelayed(tidy, 3000); }
  /** Timed test runs only: other settings while the game runs, so that two of them can be compared in the same place. */
  @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); if (!Options.test || opt == null || i.getExtras() == null) return; if (i.hasExtra("fps")) opt.num("fps", i.getIntExtra("fps", 60), true); if (i.hasExtra("rate")) opt.num("rate", i.getIntExtra("rate", 0), true); if (i.hasExtra("ach")) for (String x : i.getStringExtra("ach").split(",")) pop(x); if (i.hasExtra("sharp")) opt.on("sharp", i.getBooleanExtra("sharp", true)); if (i.hasExtra("hud")) opt.on("hud", i.getBooleanExtra("hud", true)); if (i.hasExtra("cpu")) opt.num("cpu", i.getIntExtra("cpu", 0), true); if (i.hasExtra("cool")) opt.on("cool", i.getBooleanExtra("cool", true)); if (i.hasExtra("aim")) opt.num("aim", i.getIntExtra("aim", 90), true); if (i.hasExtra("fill")) opt.on("fill", i.getBooleanExtra("fill", true)); if (i.hasExtra("res")) { now = i.getIntExtra("res", now); opt.height(now); } if (i.hasExtra("fill") || i.hasExtra("res")) resize.run(); note("test settings: " + i.getExtras().keySet()); }
  void nextHeight() { List<Integer> all = Options.heights(this); int k = all.indexOf(now); now = all.get((k + 1) % all.size()); opt.height(now); say("Resolution " + Options.name(this, now)); tick.removeCallbacks(resize); tick.postDelayed(resize, 700); }
  @Override public void onConfigurationChanged(android.content.res.Configuration n) { super.onConfigurationChanged(n); if (opt != null) { tick.removeCallbacks(resize); tick.postDelayed(resize, 700); } }   // unfolded or folded

  // ---- battery and heat, looked at every 5 seconds. Changes come slowly, so that the picture does not jump back and forth
  int told, saving, turn, fakeHeat;   // told: frames a second the screen was asked for; heat: 0 fine, 1 lower resolution, 2 also 40 frames, 3 also 30
  void watchPower() { if (!started || leaving || opt == null || (told != 0 && ++turn % 10 != 0)) return; PowerManager pm = getSystemService(PowerManager.class); int fps = opt.fps();
    if (opt.on("low")) { Intent b = registerReceiver(null, new android.content.IntentFilter(Intent.ACTION_BATTERY_CHANGED)); boolean cable = b != null && b.getIntExtra("plugged", 0) != 0; int l = b == null ? 100 : b.getIntExtra("level", 100) * 100 / Math.max(1, b.getIntExtra("scale", 100)); boolean s = pm.isPowerSaveMode() || (!cable && l <= 15); if (s != (saving == 1)) { saving = s ? 1 : 0; if (told != 0 || s) say(s ? "Saving battery: 30 frames a second" : "Full frame rate again"); } if (s) fps = Math.min(fps, 30); }
    float head = pm.getThermalHeadroom(15); int st = pm.getCurrentThermalStatus(); if (fakeHeat > 0) head = turn < fakeHeat * 2 ? 1.05f : .5f; if (turn % 120 == 0) note(String.format(java.util.Locale.ROOT, "heat %.2f of the limit, state %d, level %d", head, st, level));
    if (opt.on("cool")) fps = cool(head, st, fps); else if (level > 0) { level = 0; level(); }
    sharp(opt.on("sharp")); hud(opt.on("sharp") && opt.on("hud")); tune(fps, opt.saver() ? 1 : 0, opt.rate()); if (fps != told) { told = fps; Surface s = surf == null ? null : surf.getHolder().getSurface(); if (s != null && s.isValid()) s.setFrameRate(fps, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT); } }
  // Keeping the phone from getting hot while holding the frame rate. The warmer the phone, the lower the picture's cost, in proportion, starting well before the limit,
  // because the phone answers minutes late: from 3 degrees below the aim the levels go up evenly and reach the lowest resolution at the aim.
  // Level 1 works out light and shadow for every second pixel; each further level takes 13% off the picture's height (the upscaler fills the screen), down to 540 lines;
  // only above the aim come 40 and 30 frames a second. head: 1.0 is where Android calls the phone seriously hot (45 degrees on the Fold7's skin sensor), 0.1 is 3 degrees.
  int level, calm; long stepAt;
  int baseH() { return Options.size(this, opt.height())[1]; } int levelH(int l) { int b = baseH(); if (l < 2) return b; int h = (int) Math.round(b * Math.pow(.87, l - 1)) & ~1; return Math.max(Math.min(b, 540), h); } int lowest() { int l = 1; while (levelH(l + 1) < levelH(l)) l++; return l; }
  float aim() { return opt.num("aim", 93) / 100f; }
  int cool(float head, int st, int fps) { long t = android.os.SystemClock.elapsedRealtime() / 1000; float aim = aim(); if (Float.isNaN(head)) return fps; boolean severe = st >= PowerManager.THERMAL_STATUS_SEVERE; int low = lowest();
    int want = Math.max(0, Math.min(low, Math.round((head - (aim - .10f)) / .10f * low))); if (head >= aim + .06f || severe) want = low + 2; else if (head >= aim + .04f) want = low + 1; else if (level > low && head >= aim + .01f) want = level;   // frames a second are touched only close to "seriously hot"; they come back once the phone is at the aim again
    if (want > level && t - stepAt >= 15) { level = Math.min(want, level + (want - level >= 3 ? 2 : 1)); stepAt = t; calm = 0; level(); if (!said) { said = true; say("Keeping the phone cool: the picture's detail adapts."); } }
    else if (want < level) { if (++calm >= 12 && acted == 0) { level--; stepAt = t; calm = 0; level(); } } else calm = 0;
    return level > low ? Math.min(fps, level == low + 1 && fps > 40 ? 40 : 30) : fps; } boolean said;
  void level() { int low = lowest(), h = levelH(Math.min(level, low)); note("heat level " + level + ": light " + (level > 0 ? "coarse" : "fine") + ", " + h + " lines" + (level > low ? ", fewer frames" : "")); light(level > 0 ? 1 : 0); int want = h >= baseH() ? opt.height() : h; if (acted != 0 && Options.size(this, want)[1] > Options.size(this, now)[1]) return; if (Options.size(this, want)[1] != Options.size(this, now)[1]) { now = want; resize.run(); } }

  // ---- memory watch. Android ends an app without warning when memory runs out, so the game gives way first: a smaller picture, and if that is not enough it closes itself after its save is written
  int low; long acted, fakeLow; boolean leaving;   // fakeLow: test only, pretends memory is short (am start --ei lowmem SECONDS)
  void watchMemory() { if (leaving || !started) return; android.app.ActivityManager.MemoryInfo m = Options.memory(this); if (fakeLow > 0 && android.os.SystemClock.elapsedRealtime() > fakeLow) { m.availMem = m.threshold / 3; m.lowMemory = true; } boolean tight = m.lowMemory || m.availMem < m.threshold * 5 / 4; low = tight ? low + 1 : 0; if (low < 4) return; long t = android.os.SystemClock.elapsedRealtime(); boolean first = acted == 0 || t - acted > 60000; if (!first && t - acted < 10000) return;
    note("memory is low: " + (m.availMem >> 20) + " MB free, Android's limit is " + (m.threshold >> 20)); List<Integer> all = Options.heights(this); int h = Options.size(this, now)[1], k = 0; while (k + 1 < all.size() && Options.size(this, all.get(k + 1))[1] < h) k++;
    if (Options.size(this, all.get(k))[1] < h) { acted = t; now = all.get(k); say("Memory is low. Resolution lowered to " + Options.name(this, now) + "."); resize.run(); return; }
    if (first) { acted = t; trim(); return; } if (m.availMem < m.threshold / 2) shut("memory"); }
  void shut(String why) { if (leaving) return; leaving = true; say("The phone is running out of memory. The game closes now, your last save is kept."); tick.postDelayed(() -> new Thread(() -> leave(why)).start(), 1800); }
  void toggleDebug() { debug = !debug; getPreferences(0).edit().putBoolean("debug", debug).apply(); view.invalidate(); }

  /** On-screen controls: every button of an Xbox pad, two sticks, and the debug overlay. Touch anywhere free on the left to move,
   *  anywhere free on the right to turn the camera. With a real controller connected they are hidden; a touch brings them back for a few seconds. */
  class Pad extends View {
    int keys, lt, rt; float lx, ly, rx, ry; boolean shown = true, dbgHeld, resHeld; final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG); int ls = -1, rs = -1; float lcx, lcy, rcx, rcy; final java.util.HashMap<Integer, Integer> held = new java.util.HashMap<>();   // held: which button each finger is holding
    static final int LT = -1, RT = -2, DBG = -3, RES = -4;
    // name, what it presses, x (from the left, or the right if negative, or the middle if C), y (from the top, or the bottom if negative), radius; in hundredths of the screen height
    final Object[][] B = {{"A", 0x1000, -30, -14, 8f}, {"B", 0x2000, -16, -28, 8f}, {"X", 0x4000, -44, -28, 8f}, {"Y", 0x8000, -30, -42, 8f}, {"LT", LT, 14, 10, 6.5f}, {"LB", 0x100, 31, 10, 6.5f}, {"RT", RT, -14, 10, 6.5f}, {"RB", 0x200, -31, 10, 6.5f},
      {"SEL", 0x20, 1000 - 13, 8, 5f}, {"≡", 0x10, 1000, 8, 5f}, {"FPS", DBG, 1000 + 13, 8, 5f}, {"RES", RES, 1000 + 26, 8, 5f}, {"↑", 1, 18, 27, 4.8f}, {"↓", 2, 18, 45, 4.8f}, {"←", 4, 9, 36, 4.8f}, {"→", 8, 27, 36, 4.8f}, {"L3", 0x40, 49, -10, 5f}, {"R3", 0x80, -84, -10, 5f}};
    Pad(Context c) { super(c); }
    float u() { return Math.min(getHeight(), getWidth() / 1.9f) / 100f; }
    float bx(int i) { int v = (int) B[i][2]; return v >= 900 ? getWidth() / 2f + (v - 1000) * u() : v < 0 ? getWidth() + v * u() : v * u(); }
    float by(int i) { int v = (int) B[i][3]; return v < 0 ? getHeight() + v * u() : v * u(); }
    float r(int i) { return (float) B[i][4] * u(); } int code(int i) { return (int) B[i][1]; }
    final Runnable hide = () -> { if (!anyPad()) return; if (ls >= 0 || rs >= 0 || !held.isEmpty()) show(true); else show(false); };   // not while a finger still holds something
    void show(boolean s) { tick.removeCallbacks(hide); if (s && anyPad()) tick.postDelayed(hide, 4000); if (shown != s) { shown = s; if (!s) { drop(); send(0); } invalidate(); } }
    void drop() { held.clear(); keys = lt = rt = 0; ls = rs = -1; lx = ly = rx = ry = 0; }
    void stick(Canvas c, float x, float y, float dx, float dy, float r, String n) { float u = u(); p.setColor(0x20ffffff); c.drawCircle(x, y, r * u, p); p.setColor(0x60ffffff); c.drawCircle(x + dx * r * u, y + dy * r * u, r * .44f * u, p); if (n != null) { p.setColor(0x90ffffff); p.setTextSize(3.2f * u); c.drawText(n, x, y + r * u * .85f, p); } }
    @Override protected void onDraw(Canvas c) { float u = u(); p.setTextAlign(Paint.Align.CENTER);
      if (debug) { p.setTypeface(Typeface.MONOSPACE); p.setTextSize(3.1f * u); String[] l = info.split("\n"); float w = 0; for (String s : l) w = Math.max(w, p.measureText(s)); float y = 15 * u; p.setColor(0x90000000); c.drawRect(getWidth() / 2f - w / 2 - u, y, getWidth() / 2f + w / 2 + u, y + l.length * 4 * u + u, p); p.setColor(0xffb0ff90); for (int i = 0; i < l.length; i++) c.drawText(l[i], getWidth() / 2f, y + (i + .9f) * 4 * u, p); p.setTypeface(Typeface.DEFAULT); }
      if (!shown) return;
      for (int i = 0; i < B.length; i++) { int k = code(i); boolean on = k == LT ? lt > 0 : k == RT ? rt > 0 : k == DBG ? debug : k == RES ? false : (keys & k) != 0; p.setColor(on ? 0x90ffffff : 0x30ffffff); c.drawCircle(bx(i), by(i), r(i), p); p.setColor(0xb0ffffff); String n = (String) B[i][0]; p.setTextSize(r(i) * (n.length() > 2 ? .65f : .9f)); c.drawText(n, bx(i), by(i) + r(i) * .3f, p); }
      stick(c, ls >= 0 ? lcx : 26 * u, ls >= 0 ? lcy : getHeight() - 26 * u, lx, ly, 16, "move"); stick(c, rs >= 0 ? rcx : getWidth() - 68 * u, rs >= 0 ? rcy : getHeight() - 20 * u, rx, ry, 13, "camera"); }
    @Override public boolean onTouchEvent(MotionEvent e) { boolean was = shown; if (!was && e.getActionMasked() != MotionEvent.ACTION_DOWN) return true; show(true); if (!was) { return false; } int a = e.getActionMasked(), ai = e.getActionIndex(); boolean up = a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP; if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_CANCEL) held.clear(); if (up) held.remove(e.getPointerId(ai)); keys = lt = rt = 0; boolean l = false, r = false, dbg = false, res = false; float w = getWidth(), u = u();
      for (int i = 0; i < e.getPointerCount() && a != MotionEvent.ACTION_CANCEL; i++) { if (up && i == ai) continue; float x = e.getX(i), y = e.getY(i); int id = e.getPointerId(i);
        if (id != ls && id != rs) { int hit = -1; double best = 1.25; for (int k = 0; k < B.length; k++) { double d = Math.hypot(x - bx(k), y - by(k)) / r(k); if (d < best) { best = d; hit = k; } }
          // A finger keeps its button until it lifts or clearly reaches another one: a thumb that wanders a little during "hold Y" must not let go
          Integer had = held.get(id); if (had != null && (hit < 0 || best > .8)) hit = had; if (hit >= 0) held.put(id, hit);
          if (hit >= 0) { int k = code(hit); if (k == LT) lt = 255; else if (k == RT) rt = 255; else if (k == DBG) dbg = true; else if (k == RES) res = true; else keys |= k; continue; }
          boolean dn = (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) && i == ai; if (!dn) continue; if (x < w * .42f && ls < 0) { ls = id; lcx = x; lcy = y; } else if (x > w * .5f && rs < 0) { rs = id; rcx = x; rcy = y; } }
        if (id == ls) { l = true; float m = (float) Math.max(1, Math.hypot(x - lcx, y - lcy) / (16 * u)); lx = (x - lcx) / (16 * u) / m; ly = (y - lcy) / (16 * u) / m; } if (id == rs) { r = true; float m = (float) Math.max(1, Math.hypot(x - rcx, y - rcy) / (13 * u)); rx = (x - rcx) / (13 * u) / m; ry = (y - rcy) / (13 * u) / m; } }
      if (!l) { ls = -1; lx = ly = 0; } if (!r) { rs = -1; rx = ry = 0; } if (dbg && !dbgHeld) toggleDebug(); dbgHeld = dbg; if (res && !resHeld) nextHeight(); resHeld = res; send(0); invalidate(); return true; }
  }
}
