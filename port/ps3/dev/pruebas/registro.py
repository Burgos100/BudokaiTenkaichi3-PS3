# A console's log (BT3_REGISTRO/registro_*.txt): a line for each stretch of a fight, its summaries, and the slow steps' causes.
#   python port/ps3/dev/pruebas/registro.py <file>
import re, statistics as st, sys

text = open(sys.argv[1], encoding='utf8', errors='replace').read()
lines = text.split('\n')
at = [i for i, l in enumerate(lines) if 'tramo de combate' in l]
for i, end in zip(at, at[1:] + [len(lines)]):
    if int(re.search(r', (\d+) s:', lines[i])[1]) < 8:
        continue
    block = '\n'.join(lines[i:end])
    get = lambda p: (re.search(p, block) or [0, '-'])[1]
    chip = re.search(r'chip por imagen \(\d+ medidas\): (.*)', block)
    parts = ' '.join(f'{n[:8]} {int(u) / 1000:.1f}'
                     for n, u in re.findall(r'(?:\+ |^)([^+]+?) (\d+) us \d+ Kpx \d+ dib', chip[1])) if chip else ''
    print(lines[i].split()[0], 'dividida' if 'dividida' in lines[i] else 'entera', 'escena', get(r'escena a (\d+)'), '| chip', get(r'chip grafico ([\d.]+)'),
          '| intermedias', get(r'(\d+) imagenes intermedias'), 'de', get(r'intermedias en (\d+)'), '| hilo de dibujo', get(r'dibujados \d+ a (\d+)'), 'us, texturas', get(r'texturas (\d+)'), '|', parts)
print()
print('\n'.join(sorted(set(re.findall(r'RESUMEN del combate.*', text)))))
print()
measuring = False
for line in lines:
    message = re.sub(r'^\s*\d+\.\d+\s{2}', '', line)
    if message.startswith('MEDIDOR:'):
        measuring = True
    if measuring and (message.startswith(('MEDIDOR', 'RESUMEN DEL MEDIDOR', '  caso ', '  deriva '))
                      or re.match(r'  [+-]\d+\.\d+ ms  ', message)):
        print(message)
    if message.startswith(('MEDIDOR TERMINADO', 'MEDIDOR CANCELADO', 'MEDIDOR FALLIDO')):
        print()
        measuring = False
slow = [{k: int((re.search(p, l) or [0, 0])[1]) for k, p in (('texturas', r'texturas (\d+)'), ('chip', r'acabada (\d+)'), ('h', r'a (\d+) lineas'))}
        for l in lines if 'imagen lenta de combate' in l]
for h in sorted({s['h'] for s in slow}):
    s = [x for x in slow if x['h'] == h]
    print(f"{h} lineas: {len(s)} pasos lentos; con mas de 4 ms de texturas {sum(x['texturas'] > 4000 for x in s)}; con el chip a mas de 31 ms {sum(x['chip'] > 31000 for x in s)}; chip mediano {st.median(x['chip'] for x in s) / 1000:.1f} ms")
