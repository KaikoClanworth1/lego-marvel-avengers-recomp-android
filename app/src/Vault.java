package dev.recomp.lar;
import android.content.*; import android.security.keystore.*; import android.util.Base64; import java.nio.ByteBuffer; import java.security.KeyStore; import java.util.Arrays; import javax.crypto.*; import javax.crypto.spec.GCMParameterSpec;
/** Keeps the Steam login token encrypted with a key that never leaves the phone's secure key store. */
final class Vault {
  static final String KEY = "steam-login"; final SharedPreferences p; Vault(Context c) { p = c.getSharedPreferences("steam", 0); }
  static KeyStore store() throws Exception { KeyStore s = KeyStore.getInstance("AndroidKeyStore"); s.load(null); return s; }
  static SecretKey key() throws Exception { SecretKey k = (SecretKey) store().getKey(KEY, null); if (k != null) return k; KeyGenerator g = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore"); g.init(new KeyGenParameterSpec.Builder(KEY, KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT).setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build()); return g.generateKey(); }
  void save(Steam.Login l) throws Exception { Cipher c = Cipher.getInstance("AES/GCM/NoPadding"); c.init(Cipher.ENCRYPT_MODE, key()); byte[] iv = c.getIV(), x = c.doFinal((l.client + "\n" + l.id + "\n" + l.name + "\n" + l.token).getBytes("UTF-8")); p.edit().putString("login", Base64.encodeToString(ByteBuffer.allocate(1 + iv.length + x.length).put((byte) iv.length).put(iv).put(x).array(), Base64.NO_WRAP)).commit(); }
  /** The kept login, or null if there is none or the phone can no longer decrypt it. */
  Steam.Login load() { String s = p.getString("login", null); if (s == null) return null; try { byte[] b = Base64.decode(s, 0); int n = b[0]; Cipher c = Cipher.getInstance("AES/GCM/NoPadding"); c.init(Cipher.DECRYPT_MODE, key(), new GCMParameterSpec(128, b, 1, n)); String[] v = new String(c.doFinal(b, 1 + n, b.length - 1 - n), "UTF-8").split("\n", 4); Steam.Login l = new Steam.Login(); l.client = Long.parseLong(v[0]); l.id = Integer.parseInt(v[1]); l.name = v[2]; l.token = v[3]; return l; } catch (Exception e) { return null; } }
  void clear() { p.edit().clear().commit(); try { store().deleteEntry(KEY); } catch (Exception e) { } }
}
