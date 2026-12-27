# The app's icon is the game's real Steam icon. It is taken from Steam on this PC when the app is built; nothing of it is kept in the project.
import sys, os, winreg
from PIL import Image, ImageDraw, ImageFilter
steam = winreg.QueryValueEx(winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Valve\Steam'), 'SteamPath')[0]; res = sys.argv[1]
im = Image.open(steam + '/steam/games/b3791fe7871bfe7ede00135b56a131be841d8b59.ico').convert('RGB'); assert im.size == (256, 256), im.size
# Android shows the middle two thirds in a round or rounded shape: the picture is made a little smaller so the logo is not cut off, on a blurred copy of itself
N = 432; n = 268; back = im.resize((N, N)).filter(ImageFilter.GaussianBlur(26)); m = Image.new('L', (N, N), 0); a = (N - n) // 2; ImageDraw.Draw(m).rectangle((a + 7, a + 7, a + n - 8, a + n - 8), fill=255); m = m.filter(ImageFilter.GaussianBlur(4))
top = Image.new('RGB', (N, N)); top.paste(im.resize((n, n), Image.LANCZOS), (a, a)); back.paste(top, (0, 0), m)
os.makedirs(res + '/mipmap-xxxhdpi', exist_ok=True); os.makedirs(res + '/mipmap-anydpi-v26', exist_ok=True); back.save(res + '/mipmap-xxxhdpi/art.png')
open(res + '/mipmap-anydpi-v26/icon.xml', 'w').write('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"><background android:drawable="@android:color/black"/><foreground android:drawable="@mipmap/art"/></adaptive-icon>')
