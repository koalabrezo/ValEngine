# Stops what must never be published: the key, type mappings, files read from the game and paths of someone's computer.
# macOS/Linux counterpart to tools/check_clean.ps1. Looks at every commit, not only at the last one.
# Originally from https://github.com/20ch/Val-Macos (GPL 3.0).
import base64, os, re, subprocess, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
git = lambda *a: subprocess.run(['git', '-C', root, *a], stdout=subprocess.PIPE, check=True).stdout
GAME = re.compile(r'(\.(usmap|pak|ucas|utoc|sig|uasset|uexp|ubulk|umap|wem|bnk|pck|weapon|hands|agent|skins|icons|map|air|bot|fx|hud|spike|abilities|tex'
                  r'|sounds|voices|version)|(^|/)\.env)$')
KEY = re.compile(rb'(?<![0-9a-fA-F])(?=[0-9]*[a-fA-F])[0-9a-fA-F]{64}(?![0-9a-fA-F])|0x[0-9a-fA-F]{64}(?![0-9a-fA-F])')
HOME = re.compile(rb'Users[\\/]+' + re.escape(os.path.basename(os.path.expanduser('~')).encode()) + rb'[\\/]')
mine = []
try:
    found = re.search(r'VAL_AES_KEY\s*=\s*"?(?:0x)?([0-9a-fA-F]{64})', open(os.path.join(root, '.env')).read())
    if found:
        raw = bytes.fromhex(found[1])
        mine = [raw, base64.b64encode(raw).rstrip(b'='), found[1].upper().encode()]
except FileNotFoundError:
    pass

bad, seen = set(), set()
objects = [l.split(' ', 1) for l in git('rev-list', '--objects', '--all').decode().splitlines() if ' ' in l]
staged = [[l.split()[1], l.split('\t', 1)[1]] for l in git('ls-files', '-s').decode().splitlines() if not l.startswith('160000')]
for sha, path in objects + staged:
    if not path or (sha, path) in seen or git('cat-file', '-t', sha).strip() != b'blob': continue
    seen.add((sha, path))
    data = git('cat-file', 'blob', sha)
    if GAME.search(path): bad.add(f'{path}: a file of the game or of this computer')
    if KEY.search(data) or KEY.search(data.replace(b'\0', b'')): bad.add(f'{path}: 64 hexadecimal digits, as a key')
    if HOME.search(data): bad.add(f'{path}: a path of this computer')
    if any(m in data or m in data.upper() for m in mine): bad.add(f'{path}: THE KEY')
if bad: sys.exit('\n'.join(sorted(bad)) + f'\n{len(bad)} things that cannot be published.')
print(f'Clean: {len(seen)} files, no key and nothing of the game' + ('.' if mine else ' (no .env here to compare with).'))
