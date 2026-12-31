# Makes the beta's folder, to be shared, and its zip (no game data in them): build.sh usb and build.sh beta first.
import os, shutil, struct
here = os.path.dirname(os.path.abspath(__file__))
os.chdir(os.path.join(here, '../../build'))
out = 'online-carpeta'
dst = out + '/GAMES/BT3-Online'
if os.path.exists(out):
    raise SystemExit(out + ' is already there')
shutil.copytree('ps3/usb/GAMES/BT3', dst, ignore=shutil.ignore_patterns('bt3-usa'))
shutil.copy('ps3/beta/USRDIR/bt3_settings.txt', dst + '/PS3_GAME/USRDIR/')
for name in 'PONER MI ISO.bat', 'LEEME-BT3-Online.txt':
    shutil.copy(os.path.join(here, name), out)
p = dst + '/PS3_GAME/PARAM.SFO'
b = bytearray(open(p, 'rb').read())
old, new = b'Dragon Ball Z: Budokai Tenkaichi 3', b'BT3 Online (beta)'
i = b.index(old)
b[i:i + len(old)] = new.ljust(len(old), b'\0')
_, _, keys, data, n = struct.unpack_from('<4sIIII', b)
for e in range(20, 20 + 16 * n, 16):  # the title's length is in its entry too
    if data + struct.unpack_from('<I', b, e + 12)[0] == i:
        struct.pack_into('<I', b, e + 4, len(new) + 1)
open(p, 'wb').write(b)
shutil.make_archive('BT3-Online-beta-carpeta', 'zip', out)
