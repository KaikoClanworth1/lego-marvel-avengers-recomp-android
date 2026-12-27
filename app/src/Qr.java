package dev.recomp.lar;
import java.nio.charset.StandardCharsets;
/** Makes a QR code (byte mode, error correction L, versions 1 to 5) for a text of up to 106 bytes. */
final class Qr {
  static final int[] DATA = {19, 34, 55, 80, 108}, ECC = {7, 10, 15, 20, 26};
  static boolean[][] make(String text) {
    byte[] t = text.getBytes(StandardCharsets.UTF_8); int v = 0; while (v < 5 && t.length + 2 > DATA[v]) v++; if (v == 5) throw new IllegalArgumentException("text too long for the QR code");
    int nd = DATA[v], ne = ECC[v], n = 21 + 4 * v; int[] cw = new int[nd + ne]; int bit = 0;
    int[][] parts = new int[t.length + 2][]; parts[0] = new int[]{4, 4}; parts[1] = new int[]{t.length, 8}; for (int i = 0; i < t.length; i++) parts[i + 2] = new int[]{t[i] & 255, 8};
    for (int[] p : parts) for (int i = p[1] - 1; i >= 0; i--, bit++) cw[bit >> 3] |= (p[0] >> i & 1) << (7 - (bit & 7));
    for (int i = (Math.min(bit + 4, nd * 8) + 7) / 8, k = 0; i < nd; i++, k++) cw[i] = (k & 1) == 0 ? 0xEC : 0x11;
    int[] g = {1}; for (int i = 0, r = 1; i < ne; i++, r = mul(r, 2)) { int[] h = new int[g.length + 1]; for (int k = 0; k < g.length; k++) { h[k] ^= g[k]; h[k + 1] ^= mul(g[k], r); } g = h; }
    int[] rem = new int[nd + ne]; System.arraycopy(cw, 0, rem, 0, nd); for (int i = 0; i < nd; i++) { int f = rem[i]; for (int k = 0; k < g.length; k++) rem[i + k] ^= mul(g[k], f); } System.arraycopy(rem, nd, cw, nd, ne);
    boolean[][] m = new boolean[n][n], fix = new boolean[n][n];
    finder(m, fix, 0, 0); finder(m, fix, n - 7, 0); finder(m, fix, 0, n - 7);
    for (int i = 8; i < n - 8; i++) { m[6][i] = m[i][6] = (i & 1) == 0; fix[6][i] = fix[i][6] = true; }
    if (v > 0) { int c = n - 7; for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { m[c + y][c + x] = Math.max(Math.abs(x), Math.abs(y)) != 1; fix[c + y][c + x] = true; } }
    for (int i = 0; i < 9; i++) fix[8][i] = fix[i][8] = true; for (int i = 0; i < 8; i++) fix[8][n - 1 - i] = fix[n - 1 - i][8] = true;
    int b = 0; for (int x = n - 1, up = 1; x > 0; x -= 2, up ^= 1) { if (x == 6) x--; for (int k = 0; k < n; k++) { int y = up == 1 ? n - 1 - k : k; for (int d = 0; d < 2; d++) if (!fix[y][x - d]) { if (b < cw.length * 8) m[y][x - d] = (cw[b >> 3] >> (7 - (b & 7)) & 1) == 1; b++; } } }
    boolean[][] best = null; int low = Integer.MAX_VALUE; for (int k = 0; k < 8; k++) { boolean[][] r = mask(m, fix, n, k); int s = score(r, n); if (s < low) { low = s; best = r; } } return best; }
  static int mul(int a, int b) { int r = 0; for (; b > 0; b >>= 1) { if ((b & 1) == 1) r ^= a; a <<= 1; if (a > 255) a ^= 0x11D; } return r; }
  static void finder(boolean[][] m, boolean[][] fix, int px, int py) { int n = m.length; for (int y = -1; y < 8; y++) for (int x = -1; x < 8; x++) { int X = px + x, Y = py + y; if (X < 0 || Y < 0 || X >= n || Y >= n) continue; int d = Math.max(Math.abs(x - 3), Math.abs(y - 3)); m[Y][X] = d == 3 || d <= 1; fix[Y][X] = true; } }
  static boolean[][] mask(boolean[][] m, boolean[][] fix, int n, int k) { boolean[][] r = new boolean[n][n];
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { boolean f; switch (k) { case 0: f = (x + y) % 2 == 0; break; case 1: f = y % 2 == 0; break; case 2: f = x % 3 == 0; break; case 3: f = (x + y) % 3 == 0; break; case 4: f = (y / 2 + x / 3) % 2 == 0; break; case 5: f = x * y % 2 + x * y % 3 == 0; break; case 6: f = (x * y % 2 + x * y % 3) % 2 == 0; break; default: f = ((x + y) % 2 + x * y % 3) % 2 == 0; } r[y][x] = m[y][x] ^ (f && !fix[y][x]); }
    int d = 1 << 3 | k, e = d << 10; for (int i = 14; i >= 10; i--) if ((e >> i & 1) == 1) e ^= 0x537 << (i - 10); int w = (d << 10 | e) ^ 0x5412;   // level L = 01
    for (int i = 0; i < 15; i++) { boolean o = (w >> i & 1) == 1; if (i < 6) r[i][8] = o; else if (i < 8) r[i + 1][8] = o; else if (i == 8) r[8][7] = o; else r[8][14 - i] = o; if (i < 8) r[8][n - 1 - i] = o; else r[n - 15 + i][8] = o; } r[n - 8][8] = true; return r; }
  static int score(boolean[][] r, int n) { int s = 0, dark = 0; for (int a = 0; a < 2; a++) for (int y = 0; y < n; y++) { int run = 0, w = 0; boolean last = false; for (int x = 0; x < n; x++) { boolean c = a == 0 ? r[y][x] : r[x][y]; if (x > 0 && c == last) run++; else run = 1; last = c; if (run == 5) s += 3; else if (run > 5) s++; w = (w << 1 | (c ? 1 : 0)) & 0x7ff; if (x >= 10 && (w == 0x5d0 || w == 0x05d)) s += 40; } }
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { if (r[y][x]) dark++; if (x > 0 && y > 0 && r[y][x] == r[y - 1][x] && r[y][x] == r[y][x - 1] && r[y][x] == r[y - 1][x - 1]) s += 3; } return s + Math.abs(dark * 20 / (n * n) - 10) * 10; }
}
