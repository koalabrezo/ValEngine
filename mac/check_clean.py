#!/usr/bin/env python3
"""tools/check_clean.ps1 for the Mac: stops what must never be published, such as keys, mappings, files read from the game and paths of someone's computer.
  check_clean.py            the files git follows here
  check_clean.py <folder>   every file of a folder, such as the one of a release"""
import base64, os, re, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) > 1:
    files = [os.path.join(r, f) for r, _, fs in os.walk(sys.argv[1]) for f in fs]
else:
    files = [os.path.join(root, f) for f in subprocess.run(['git', '-C', root, '-c', 'core.quotepath=off', 'ls-files'], capture_output=True, text=True).stdout.split('\n') if f]
files = [f for f in files if os.path.isfile(f)]
GAME = re.compile(r'\.(usmap|pak|ucas|utoc|sig|uasset|uexp|ubulk|umap|wem|bnk|pck|weapon|hands|agent|skins|icons|map|air|amb|bot|fx|hud|spike|abilities|tex|sounds|voices|version|cso)$')
keys = []
for env in (os.path.join(root, '.env'), os.path.expanduser('~/Games/ValEngine/.env')):
    if os.path.exists(env):
        m = re.search(r'VAL_AES_KEY\s*=\s*"?(?:0x)?([0-9a-fA-F]{64})', open(env).read())
        if m: keys.append(m[1].lower())
found = set()
for f in files:
    if GAME.search(f) or os.path.basename(f) == '.env':
        found.add(f'{f}: a file of the game or of this computer'); continue
    raw = open(f, 'rb').read(); low = raw.lower(); thin = re.sub(rb'0x|[\s,_\-\0]', b'', low)
    for k in keys:
        b = bytes.fromhex(k)
        if k.encode() in thin or b in raw or base64.b64encode(b).rstrip(b'=') in raw: found.add(f'{f}: THE KEY')
    isCode = b'\0' not in raw[:4096]
    if isCode and re.search(rb'(?<![0-9a-fA-F])(?=[0-9]*[a-fA-F])[0-9a-fA-F]{64}(?![0-9a-fA-F])', raw): found.add(f'{f}: 64 hexadecimal digits, as a key')
    user = os.environ.get('USER', '')
    if user and re.search(rb'(?i)Users[\\/]+' + re.escape(user.encode()) + rb'[\\/]', raw): found.add(f'{f}: a path of this computer')
if found:
    print('\n'.join(sorted(found))); sys.exit(f'{len(found)} things that cannot be published.')
print(f'Clean: {len(files)} files, no key and nothing of the game' + ('' if keys else ' (no .env here to compare with)') + '.')
