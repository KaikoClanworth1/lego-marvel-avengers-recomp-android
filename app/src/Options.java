package dev.recomp.lar;
import android.app.ActivityManager; import android.app.ApplicationExitInfo; import android.content.*; import android.graphics.Rect; import android.view.WindowManager; import java.io.*; import java.nio.charset.StandardCharsets; import java.nio.file.*; import java.util.*; import java.util.regex.*;
/** The game's own options, read from and written to its settings file, plus the picture size and what this phone can take. */
final class Options {
  static final int FULL = -1; static final int[] HEIGHTS = {480, 540, 720, 900, 1080, 1260};
  final Context c; final SharedPreferences prefs; final File file;
  /** Timed test runs play with a copy of the saves and with settings of their own, so that they never change the real ones. */
  static boolean test; static String dir() { return test ? "testuser" : "user"; }
  static void startTest(Context c) throws IOException { test = true; prefs(c).edit().clear().commit(); Path a = new File(c.getExternalFilesDir(null), "user").toPath(), b = new File(c.getExternalFilesDir(null), "testuser").toPath(); if (Files.exists(b)) try (java.util.stream.Stream<Path> s = Files.walk(b)) { for (Path p : (Iterable<Path>) s.sorted(Comparator.reverseOrder())::iterator) Files.delete(p); } if (Files.exists(a)) try (java.util.stream.Stream<Path> s = Files.walk(a)) { for (Path p : (Iterable<Path>) s::iterator) Files.copy(p, b.resolve(a.relativize(p).toString())); } }
  Options(Context c) { this.c = c; prefs = prefs(c); file = new File(c.getExternalFilesDir(null), dir() + "/Warner Bros. Interactive Entertainment/LEGO MARVEL's Avengers/PCCONFIG.TXT"); }

  // ---- picture size. The picture has the shape of the screen in use ("fill", the 3D world shows more), or is 16:9 with black bars
  // FULL: as sharp as the screen shows, but on a nearly square (unfolded) screen no more pixels than 16:9 would have there; NATIVE: every pixel of it
  static final int NATIVE = -2; static SharedPreferences prefs(Context c) { return c.getSharedPreferences(test ? "Test" : "Main", Context.MODE_PRIVATE); } static boolean fill(Context c) { return prefs(c).getBoolean("fill", true); }
  static int[] screen(Context c) { Rect r = c.getSystemService(WindowManager.class).getMaximumWindowMetrics().getBounds(); return new int[]{Math.max(r.width(), r.height()), Math.min(r.width(), r.height())}; }
  static double shape(Context c) { int[] s = screen(c); return fill(c) ? (double) s[0] / s[1] : 16 / 9.; }
  static int[] full(Context c) { int[] s = screen(c); double a = shape(c); int h = Math.min(s[1], (int) Math.round(s[0] / a)); if (a < 16 / 9.) h = Math.min(h, (int) Math.sqrt(s[0] * (s[0] * 9 / 16.) / a)); h &= ~1; return new int[]{Math.min(s[0] & ~1, wide(c, h)), h}; }
  static int wide(Context c, int h) { return ((int) Math.round(h * shape(c)) + 1) & ~1; }
  static int[] size(Context c, int height) { if (height == NATIVE && fill(c)) { int[] s = screen(c); return new int[]{s[0] & ~1, s[1] & ~1}; } int[] f = full(c); return height < 0 || height >= f[1] ? f : new int[]{wide(c, height), height}; }
  /** The sizes worth offering on this screen: everything smaller than the screen, then the full screen. */
  static List<Integer> heights(Context c) { int f = full(c)[1]; List<Integer> l = new ArrayList<>(); for (int h : HEIGHTS) if (h < f) l.add(h); l.add(FULL); if (size(c, NATIVE)[1] > f) l.add(NATIVE); return l; }
  static String name(Context c, int height) { int[] s = size(c, height); return s[0] + " x " + s[1] + (height == NATIVE ? " (every pixel)" : height == FULL ? size(c, NATIVE)[1] > s[1] ? " (sharp)" : " (full screen)" : ""); }
  // ---- power: pictures a second, processor, how finely surfaces are coloured, what happens when the battery is low or the phone gets hot
  int num(String k, int other) { return prefs.getInt(k, other); } void num(String k, int v, boolean x) { prefs.edit().putInt(k, v).apply(); } boolean on(String k) { return prefs.getBoolean(k, true); } void on(String k, boolean v) { prefs.edit().putBoolean(k, v).apply(); }
  int fps() { return num("fps", 60); } int rate() { return num("rate", 0); } boolean saver() { return num("cpu", 0) == 1; }
  int height() { int h = prefs.getInt("height", 0); return h != 0 ? h : preset(recommended()).height; } void height(int h) { prefs.edit().putInt("height", h).apply(); }

  // ---- memory
  static ActivityManager.MemoryInfo memory(Context c) { ActivityManager.MemoryInfo m = new ActivityManager.MemoryInfo(); c.getSystemService(ActivityManager.class).getMemoryInfo(m); return m; }
  static float gb(long b) { return b / 1073741824f; }
  /** True, once per event, if Android itself ended the last game because memory ran out. */
  boolean killed() { try { for (ApplicationExitInfo i : c.getSystemService(ActivityManager.class).getHistoricalProcessExitReasons(null, 0, 1)) { if (i.getReason() != ApplicationExitInfo.REASON_LOW_MEMORY || i.getImportance() > ActivityManager.RunningAppProcessInfo.IMPORTANCE_VISIBLE || i.getTimestamp() == prefs.getLong("told", 0)) return false; prefs.edit().putLong("told", i.getTimestamp()).apply(); return true; } } catch (RuntimeException e) { } return false; }

  // ---- presets, chosen by the phone's memory. A phone sold with 12 GB reports about 10.8
  static final class Preset { final String name, about; final int height, fps, rate; final String[] values; Preset(String n, String a, int h, int f, int r, String... v) { name = n; about = a; height = h; fps = f; rate = r; values = v; } }
  static final Preset[] PRESETS = {
    new Preset("Battery", "Longest play time and a cool phone: 30 pictures a second, simpler effects", 720, 30, 1, "ShadowQuality", "1", "SoftShadowsEnabled", "0", "EdgeAAEnabled", "1", "TemporalAAEnabled", "0", "SSAOEnabled", "0", "ScreenSpaceReflectionsEnabled", "0", "DofEnabled", "0", "MotionBlurEnabled", "0", "SpeedBlurEnabled", "0", "BloomEnabled", "1"),
    new Preset("Low", "For phones with up to 5 GB of memory", 540, 60, 1, "ShadowQuality", "1", "SoftShadowsEnabled", "0", "EdgeAAEnabled", "1", "TemporalAAEnabled", "0", "SSAOEnabled", "0", "ScreenSpaceReflectionsEnabled", "0", "DofEnabled", "0", "MotionBlurEnabled", "0", "SpeedBlurEnabled", "0", "BloomEnabled", "1"),
    new Preset("Balanced", "For phones with 6 GB of memory", 720, 60, 1, "ShadowQuality", "2", "SoftShadowsEnabled", "1", "EdgeAAEnabled", "1", "TemporalAAEnabled", "0", "SSAOEnabled", "0", "ScreenSpaceReflectionsEnabled", "0", "DofEnabled", "1", "MotionBlurEnabled", "0", "SpeedBlurEnabled", "1", "BloomEnabled", "1"),
    new Preset("High", "For phones with 8 GB of memory", 720, 60, 0, "ShadowQuality", "3", "SoftShadowsEnabled", "1", "EdgeAAEnabled", "1", "TemporalAAEnabled", "1", "SSAOEnabled", "1", "ScreenSpaceReflectionsEnabled", "1", "DofEnabled", "1", "MotionBlurEnabled", "1", "SpeedBlurEnabled", "1", "BloomEnabled", "1"),
    new Preset("Very high", "For fast phones with 12 GB of memory or more", 1080, 60, 0, "ShadowQuality", "3", "SoftShadowsEnabled", "1", "EdgeAAEnabled", "1", "TemporalAAEnabled", "1", "SSAOEnabled", "1", "ScreenSpaceReflectionsEnabled", "1", "DofEnabled", "1", "MotionBlurEnabled", "1", "SpeedBlurEnabled", "1", "BloomEnabled", "1"),
    new Preset("Cool 60", "60 pictures a second without a hot phone: starts at full resolution and adapts to heat, with lighter effects", 1080, 60, 0, "ShadowQuality", "2", "SoftShadowsEnabled", "0", "EdgeAAEnabled", "1", "TemporalAAEnabled", "0", "SSAOEnabled", "0", "ScreenSpaceReflectionsEnabled", "0", "DofEnabled", "0", "MotionBlurEnabled", "0", "SpeedBlurEnabled", "0", "BloomEnabled", "1")};
  static Preset preset(int i) { return PRESETS[i]; } int recommended() { float g = gb(memory(c).totalMem); return g < 5 ? 1 : g < 6.5f ? 2 : g < 10 ? 3 : 4; }
  void use(Preset p) throws IOException { height(p.height); num("fps", p.fps, true); num("rate", p.rate, true); set(p.values); }
  int current() { Map<String, String> v = read(); for (int i = 0; i < PRESETS.length; i++) { Preset p = PRESETS[i]; boolean same = (height() == p.height || size(c, height())[1] == p.height) && fps() == p.fps && rate() == p.rate; for (int k = 0; k < p.values.length && same; k += 2) same = p.values[k + 1].equals(v.get(p.values[k].toLowerCase(Locale.ROOT))); if (same) return i; } return -1; }

  // ---- the settings file: one "Name<tabs>value" per line. Names are matched without regard to case, as the game writes some differently than it reads them
  boolean ready() { return file.isFile(); }
  String text() throws IOException { return new String(Files.readAllBytes(file.toPath()), StandardCharsets.ISO_8859_1); }
  Map<String, String> read() { Map<String, String> m = new HashMap<>(); try { Matcher x = Pattern.compile("(?m)^[ \\t]*(\\w+)[ \\t]+(-?\\w+)").matcher(text()); while (x.find()) m.put(x.group(1).toLowerCase(Locale.ROOT), x.group(2)); } catch (IOException e) { } return m; }
  static String change(String t, String name, String value) { Matcher x = Pattern.compile("(?mi)^([ \\t]*" + Pattern.quote(name) + "[ \\t]+)-?\\w+").matcher(t); if (x.find()) return t.substring(0, x.end(1)) + value + t.substring(x.end()); String nl = t.contains("\r\n") ? "\r\n" : "\n"; return t + (t.isEmpty() || t.endsWith("\n") ? "" : nl) + name + "\t" + value + nl; }
  /** Replaces the file in one step, so a crash can never leave half of it. */
  synchronized void set(String... nameValue) throws IOException { if (!ready()) { SharedPreferences.Editor e = prefs.edit(); for (int i = 0; i < nameValue.length; i += 2) e.putString("set." + nameValue[i], nameValue[i + 1]); e.apply(); return; } String t = text(), was = t; for (int i = 0; i < nameValue.length; i += 2) t = change(t, nameValue[i], nameValue[i + 1]); if (t.equals(was)) return; File n = new File(file.getPath() + ".new"); try (FileOutputStream o = new FileOutputStream(n)) { o.write(t.getBytes(StandardCharsets.ISO_8859_1)); o.getFD().sync(); } Files.move(n.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE); }
  /** Before the first start there is no settings file: choices wait in the app and are put in as soon as the game has made one. */
  String get(Map<String, String> v, String name, String other) { String s = v.get(name.toLowerCase(Locale.ROOT)); return s != null ? s : prefs.getString("set." + name, other); }
  /** Just before the game starts: the picture size and everything that was still waiting. */
  void start(int w, int h) { if (!ready()) return; try { List<String> l = new ArrayList<>(Arrays.asList("ScreenWidth", "" + w, "ScreenHeight", "" + h, "AspectRatio", "3")); SharedPreferences.Editor e = prefs.edit(); for (Map.Entry<String, ?> x : prefs.getAll().entrySet()) if (x.getKey().startsWith("set.")) { l.add(x.getKey().substring(4)); l.add("" + x.getValue()); e.remove(x.getKey()); } set(l.toArray(new String[0])); e.apply(); } catch (IOException e) { android.util.Log.w("lar", "settings", e); } }
}
