package dev.recomp.lar;
import java.io.*; import java.nio.charset.StandardCharsets; import java.nio.file.*; import java.security.MessageDigest; import java.text.SimpleDateFormat; import java.util.*;
/**
 * Keeps the game's save folder in step with Steam's cloud. Rules: a save slot is always moved as a whole; a copy of both sides is kept before anything
 * is replaced; if both sides changed the user decides; nothing is ever sent without {@link #upload} being called for it, and nothing is deleted on Steam.
 */
final class CloudSync {
  static final class Remote { String name, sha; long time; int size; }
  static final class Listing { long change, build; final Map<String, Remote> files = new TreeMap<>(); void add(String n, String sha, long time, int size) { Remote r = new Remote(); r.name = n; r.sha = sha; r.time = time; r.size = size; files.put(n.toLowerCase(Locale.ROOT), r); } }
  interface Cloud { Listing list() throws IOException; byte[] get(Remote f) throws IOException; void put(Listing seen, Map<String, byte[]> files) throws IOException; }
  enum Do { SAME, DOWNLOAD, UPLOAD, ASK }
  static final class Slot { String name; Do todo = Do.SAME; long phoneTime, steamTime; final Set<String> files = new TreeSet<>(); String title() { String s = name.substring(name.lastIndexOf('/') + 1); return s.matches("slot\\d+") ? "Slot " + s.substring(4) : s.isEmpty() ? "Settings" : s; } }
  final File dir, saves; final Cloud cloud; final long account; Listing seen; final Map<String, String> base = new TreeMap<>(); final List<Slot> slots = new ArrayList<>();
  CloudSync(File user, Cloud c, long account) throws IOException { dir = new File(user, "steam"); saves = new File(dir, "cloud"); cloud = c; this.account = account; mkdirs(saves); File f = new File(dir, "sync.txt"); if (f.exists()) { List<String> l = Files.readAllLines(f.toPath(), StandardCharsets.UTF_8); if (!l.isEmpty() && l.get(0).equals("account " + account)) for (String s : l.subList(1, l.size())) if (s.length() > 41) base.put(s.substring(41), s.substring(0, 40)); } }

  // ---- the same file names as runtime/steamlocal.h
  static String enc(String n) { StringBuilder s = new StringBuilder(); for (byte b : n.getBytes(StandardCharsets.UTF_8)) { int c = b & 255; if (c >= 'A' && c <= 'Z') c += 32; if (c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || "-_ ()".indexOf(c) >= 0 || c == '.' && s.length() > 0) s.append((char) c); else s.append(String.format("%%%02x", c)); } return s.length() == 0 ? "%" : s.toString(); }
  static String dec(String n) { ByteArrayOutputStream o = new ByteArrayOutputStream(); for (int i = 0; i < n.length(); i++) if (n.charAt(i) == '%' && i + 2 < n.length()) { o.write(Integer.parseInt(n.substring(i + 1, i + 3), 16)); i += 2; } else o.write(n.charAt(i)); return new String(o.toByteArray(), StandardCharsets.UTF_8); }
  static String hex(byte[] b) { StringBuilder s = new StringBuilder(); for (byte x : b) s.append(String.format("%02x", x)); return s.toString(); }
  static byte[] sha(byte[] b) { try { return MessageDigest.getInstance("SHA-1").digest(b); } catch (Exception e) { throw new IllegalStateException(e); } }
  static byte[] unzip(byte[] b, int size) throws IOException { try (java.util.zip.ZipInputStream z = new java.util.zip.ZipInputStream(new ByteArrayInputStream(b))) { if (z.getNextEntry() == null) throw new IOException("The save from Steam is packed in an unknown way"); ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] t = new byte[65536]; for (int n; (n = z.read(t)) > 0; ) { o.write(t, 0, n); if (o.size() > size) throw new IOException("The save from Steam has the wrong size"); } return o.toByteArray(); } }
  static void mkdirs(File f) throws IOException { if (!f.isDirectory() && !f.mkdirs()) throw new IOException("Cannot create the folder " + f.getName()); }
  static void write(File f, byte[] b, long time) throws IOException { File t = new File(f.getPath() + ".new"); try (FileOutputStream o = new FileOutputStream(t)) { o.write(b); o.getFD().sync(); } if (time > 0) t.setLastModified(time); Files.move(t.toPath(), f.toPath(), StandardCopyOption.REPLACE_EXISTING); }
  static byte[] read(File f) throws IOException { return Files.readAllBytes(f.toPath()); }
  File file(String key) { return new File(saves, enc(key)); }

  /** Looks at both sides and decides what each save slot needs. Changes nothing. */
  void compare() throws IOException { seen = cloud.list(); slots.clear(); Map<String, String> here = new TreeMap<>(); File[] fs = saves.listFiles(); if (fs == null) throw new IOException("Cannot read the save folder"); for (File f : fs) if (f.isFile() && !f.getName().endsWith(".new")) here.put(dec(f.getName()), hex(sha(read(f))));
    Map<String, Slot> by = new TreeMap<>(); Set<String> all = new TreeSet<>(here.keySet()); all.addAll(seen.files.keySet());
    for (String k : all) { String n = k.contains("/") ? k.substring(0, k.lastIndexOf('/')) : ""; Slot s = by.get(n); if (s == null) { by.put(n, s = new Slot()); s.name = n; } s.files.add(k); Remote r = seen.files.get(k); String l = here.get(k), c = r == null ? null : r.sha, b = base.get(k); if (l != null) s.phoneTime = Math.max(s.phoneTime, file(k).lastModified()); if (r != null) s.steamTime = Math.max(s.steamTime, r.time);
      Do d = l != null && l.equals(c) ? Do.SAME : l == null ? Do.DOWNLOAD : c == null ? Do.UPLOAD : l.equals(b) ? Do.DOWNLOAD : c.equals(b) ? Do.UPLOAD : Do.ASK; if (d == Do.SAME) continue; s.todo = s.todo == Do.SAME || s.todo == d ? d : Do.ASK; }
    slots.addAll(by.values()); boolean new_ = false; for (Slot s : slots) if (s.todo == Do.SAME) for (String k : s.files) if (!here.get(k).equals(base.put(k, here.get(k)))) new_ = true; if (new_) remember(); }
  void remember() throws IOException { StringBuilder s = new StringBuilder("account " + account + "\n"); for (Map.Entry<String, String> e : base.entrySet()) s.append(e.getValue()).append(' ').append(e.getKey()).append('\n'); write(new File(dir, "sync.txt"), s.toString().getBytes(StandardCharsets.UTF_8), 0); }
  Map<String, byte[]> fetch(Slot s) throws IOException { Map<String, byte[]> m = new TreeMap<>(); for (String k : s.files) { Remote r = seen.files.get(k); if (r == null) continue; byte[] b = cloud.get(r); if (!hex(sha(b)).equals(r.sha)) throw new IOException("The download of " + r.name + " is damaged. Nothing was changed."); m.put(k, b); } return m; }
  /** Copies both versions of a slot to steam/backups before one replaces the other. Keeps the newest 20 copies, and always the first one. */
  void backup(Slot s, Map<String, byte[]> steam) throws IOException { File all = new File(dir, "backups"), to; int i = 0; String t = new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(new Date()); do to = new File(all, t + "-" + String.format("%02d", i++) + " " + enc(s.title())); while (to.exists()); File p = new File(to, "phone"), q = new File(to, "steam"); mkdirs(p); mkdirs(q);
    for (String k : s.files) { File f = file(k); if (f.exists()) write(new File(p, enc(k)), read(f), f.lastModified()); if (steam.containsKey(k)) write(new File(q, enc(k)), steam.get(k), seen.files.get(k).time); }
    String[] n = all.list(); Arrays.sort(n); for (int k = 1; k < n.length - 19; k++) { for (String h : new String[]{"phone", "steam"}) { File d = new File(new File(all, n[k]), h); File[] x = d.listFiles(); if (x != null) for (File f : x) f.delete(); d.delete(); } new File(all, n[k]).delete(); } }
  /** Puts Steam's version of a slot on the phone. Everything is downloaded and checked before the first file is replaced. */
  void download(Slot s) throws IOException { Map<String, byte[]> m = fetch(s); if (m.isEmpty()) throw new IOException("Steam has no save in this slot"); backup(s, m); for (Map.Entry<String, byte[]> e : m.entrySet()) write(file(e.getKey()), e.getValue(), seen.files.get(e.getKey()).time);
    for (String k : s.files) if (!m.containsKey(k)) { file(k).delete(); base.remove(k); }   // the slot becomes exactly Steam's; the phone's own copy is in the backup
    for (String k : m.keySet()) base.put(k, seen.files.get(k).sha); remember(); }
  /** Sends the phone's version of a slot to Steam. Only called after the user agreed to it. */
  void upload(Slot s) throws IOException { long was = seen.change; Listing now = cloud.list(); if (now.change != was) throw new IOException("The saves on Steam have just changed. Please check again."); seen = now; Map<String, byte[]> old = fetch(s), send = new LinkedHashMap<>(); backup(s, old); Map<String, String> want = new TreeMap<>();
    for (String k : s.files) { File f = file(k); if (!f.exists()) continue; byte[] b = read(f); String h = hex(sha(b)); Remote r = seen.files.get(k); want.put(k, h); if (r == null || !r.sha.equals(h)) send.put(r == null ? k : r.name, b); }
    cloud.put(seen, send); seen = cloud.list(); for (Map.Entry<String, String> e : want.entrySet()) { Remote r = seen.files.get(e.getKey()); if (r == null || !r.sha.equals(e.getValue())) throw new IOException("Steam does not show the new save yet. Please check again."); } base.putAll(want); remember(); }
}
