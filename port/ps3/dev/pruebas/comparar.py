# The pictures of two runs (probar.ps1), paired by the shift between them that differs least.
#   python port/ps3/dev/pruebas/comparar.py <label A> <label B>
# Also writes port/build/pruebas/peor_0..2.png: A, B and the difference (x8) of the three worst pairs.
import os, re, sys
import numpy as np
from PIL import Image

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../build/pruebas'))

def shown(run):
    text = open(f'runs/{run}/bt3log.txt', errors='replace').read()
    return {int(p): int(n) for n, p in re.findall(r'BMPDUMP (\d+) present=(\d+)', text)}

def picture(run, n):
    return np.asarray(Image.open(f'runs/{run}/frame_{n:03d}.bmp').convert('RGB')).astype(np.int16)

A, B = sys.argv[1:3]
a, b = shown(A), shown(B)
sa, sb = {p: picture(A, n)[::8, ::8] for p, n in a.items()}, {p: picture(B, n)[::8, ::8] for p, n in b.items()}
best = []
for off in range(-60, 61):
    both = [p for p in a if p + off in b]
    if len(both) >= 8:
        best.append((np.mean([np.abs(sa[p] - sb[p + off]).mean() if sa[p].shape == sb[p + off].shape else 50 for p in both]), off))
if not best:
    sys.exit('menos de 8 capturas en comun')
off = min(best)[1]
out = []
for p in sorted(a):
    if p + off in b:
        d = np.abs(picture(A, a[p]) - picture(B, b[p + off])).max(2)
        out.append((round(float((d > 4).mean() * 100), 3), int(d.max()), p))
out.sort(reverse=True)
print('desfase', off, '| pares', len(out), '| identicos', sum(m == 0 for _, m, _ in out), '| menos de 0,05 % distinto', sum(v < .05 for v, _, _ in out))
print('peores (% de pixeles, diferencia mayor, imagen):', out[:8])
for i, (_, _, p) in enumerate(out[:3]):
    x, y = picture(A, a[p]), picture(B, b[p + off])
    sheet = Image.new('RGB', (1920, 360))
    for k, z in enumerate((x, y, np.clip(np.abs(x - y) * 8, 0, 255))):
        sheet.paste(Image.fromarray(z.astype(np.uint8)).resize((640, 360)), (k * 640, 0))
    sheet.save(f'peor_{i}.png')
