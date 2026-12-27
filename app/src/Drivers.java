package dev.recomp.lar;
import android.content.Context; import java.io.*; import java.nio.charset.StandardCharsets; import java.util.*; import java.util.zip.*;
/**
 * Graphics drivers the owner of the phone has added, for use in place of the phone's own (for example Mesa's Turnip for Adreno chips).
 * A driver package is the zip file other Android projects use too: meta.json and the driver's libraries. A driver is program code that runs inside this app,
 * so nothing is ever fetched by the app itself: only a file the user picks is taken in. Packages live in the app's private storage, where Android allows code to be loaded from.
 */
final class Drivers {
  static final class Info { File dir; String id, name = "", version = "", lib = ""; int minApi; String title() { return name.isEmpty() ? id : name + (version.isEmpty() ? "" : " (" + version + ")"); } }
  static File root(Context c) { return new File(c.getFilesDir(), "drivers"); }
  static String text(String json, String key) { try { return new org.json.JSONObject(json).optString(key, ""); } catch (Exception e) { return ""; } }
  /** A plain file name: no folders, nothing hidden. */
  static boolean plain(String n) { return n != null && n.matches("[A-Za-z0-9][A-Za-z0-9._@+-]{0,120}"); }
  static Info read(File dir) { File m = new File(dir, "meta.json"); if (!m.isFile() || m.length() > 65536) return null; try { String j = new String(java.nio.file.Files.readAllBytes(m.toPath()), StandardCharsets.UTF_8); Info i = new Info(); i.dir = dir; i.id = dir.getName(); i.name = text(j, "name"); i.version = text(j, "driverVersion"); i.lib = text(j, "libraryName"); try { i.minApi = Integer.parseInt(text(j, "minApi")); } catch (NumberFormatException e) { } return plain(i.lib) && i.lib.endsWith(".so") && new File(dir, i.lib).isFile() ? i : null; } catch (IOException e) { return null; } }
  static List<Info> list(Context c) { List<Info> l = new ArrayList<>(); File[] d = root(c).listFiles(); if (d != null) { Arrays.sort(d); for (File f : d) { Info i = f.isDirectory() ? read(f) : null; if (i != null) l.add(i); } } return l; }
  static Info find(Context c, String id) { if (id == null || !plain(id)) return null; File d = new File(root(c), id); return d.isDirectory() ? read(d) : null; }
  static void delete(File d) { File[] x = d.listFiles(); if (x != null) for (File f : x) f.delete(); d.delete(); }
  /** Takes a package in. Only meta.json and libraries with plain names are unpacked, at most 64 files and 400 MB. */
  static Info add(Context c, InputStream in) throws IOException { File tmp = new File(root(c), "new.tmp"); delete(tmp); if (!tmp.mkdirs()) throw new IOException("Cannot create the folder for the driver."); long total = 0; int n = 0; byte[] b = new byte[65536];
    try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(in))) { for (ZipEntry e; (e = z.getNextEntry()) != null; ) { if (e.isDirectory()) continue; String name = e.getName(); name = name.substring(name.lastIndexOf('/') + 1); if (!plain(name) || !(name.equals("meta.json") || name.endsWith(".so"))) continue; if (++n > 64) throw new IOException("Too many files in the package.");
        try (FileOutputStream o = new FileOutputStream(new File(tmp, name))) { for (int k; (k = z.read(b)) > 0; ) { total += k; if (total > 400L << 20) throw new IOException("The package is too large."); o.write(b, 0, k); } } } }
    catch (IOException e) { delete(tmp); throw e; } Info i = read(tmp); if (i == null) { delete(tmp); throw new IOException("This is not a driver package: meta.json or the driver library named in it is missing."); }
    if (i.minApi > android.os.Build.VERSION.SDK_INT) { delete(tmp); throw new IOException("This driver needs a newer Android version."); }
    String id = (i.name.isEmpty() ? i.lib : i.name).replaceAll("[^A-Za-z0-9]+", "-"); if (id.length() > 40) id = id.substring(0, 40); if (!plain(id)) id = "driver"; File to = new File(root(c), id); for (int k = 2; to.exists(); k++) to = new File(root(c), id + "-" + k); if (!tmp.renameTo(to)) { delete(tmp); throw new IOException("Cannot store the driver."); }
    for (File f : to.listFiles()) { f.setReadOnly(); } return read(to); }
}
