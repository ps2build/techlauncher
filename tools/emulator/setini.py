import sys
path = sys.argv[1]
pairs = dict(a.split('=', 1) for a in sys.argv[2:])
lines = open(path, encoding='utf-8', newline='').read().split('\n')
section = ''
for i, line in enumerate(lines):
    if line.startswith('['): section = line.strip()
    if section != '[EmuCore/GS]': continue
    key = line.split(' =')[0]
    if key in pairs: lines[i] = f'{key} = {pairs[key]}'
open(path, 'w', encoding='utf-8', newline='').write('\n'.join(lines))
