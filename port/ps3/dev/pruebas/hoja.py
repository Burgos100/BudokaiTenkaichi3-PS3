# A run's pictures (probar.ps1) in one sheet, with the mean brightness of each: a burnt picture stands out.
#   python port/ps3/dev/pruebas/hoja.py <label>     -> port/build/pruebas/hoja_<label>.png
import glob, os, sys
import numpy as np
from PIL import Image

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../build/pruebas'))
files = sorted(glob.glob(f'runs/{sys.argv[1]}/frame_*.bmp'))
if not files:
    sys.exit('sin capturas')
sheet = Image.new('RGB', (6 * 320, (len(files) + 5) // 6 * 180))
light = []
for i, name in enumerate(files):
    im = Image.open(name).convert('RGB')
    light.append(int(np.asarray(im)[::8, ::8].mean()))
    sheet.paste(im.resize((320, 180)), (i % 6 * 320, i // 6 * 180))
sheet.save(f'hoja_{sys.argv[1]}.png')
print(len(files), 'capturas; brillo:', *light)
