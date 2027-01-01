# Downloads VALORANT packages from Riot's public CDN (RMAN manifest) without installing the game on Windows.
#   manifest.py <manifest id> list [regex]
#   manifest.py <manifest id> get <folder> [regex]     resumable; downloads only missing or changed chunks
# Requires only macOS Python 3 and libzstd (brew install zstd).
# Originally from https://github.com/20ch/Val-Macos (GPL 3.0).
import ctypes, glob, hashlib, http.client, os, re, struct, sys, threading, time, urllib.request
from concurrent.futures import ThreadPoolExecutor

CDN = 'https://valorant.dyn.riotcdn.net/channels/public'
# English packages only; the extractor only reads en_US.
ONLY_PACKAGES = r'^ShooterGame/Content/Paks/(?!(?!en_US)[a-z]{2}_[A-Z]{2}_)'
PACKAGES = ONLY_PACKAGES

lib = next((p for p in ('/opt/homebrew/lib/libzstd.dylib', '/usr/local/lib/libzstd.dylib') if os.path.exists(p)), None)
if not lib: sys.exit('zstd is missing: brew install zstd')
zstd = ctypes.CDLL(lib)
zstd.ZSTD_decompress.restype = ctypes.c_size_t
zstd.ZSTD_decompress.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t]


def unpack(data, size):
    out = ctypes.create_string_buffer(size)
    if zstd.ZSTD_decompress(out, size, data, len(data)) != size: raise IOError('damaged piece')
    return out.raw


def fetch(url, first=None, last=None):
    for turn in range(8):
        try:
            headers = {'User-Agent': 'curl/8'}
            if first is not None: headers['Range'] = f'bytes={first}-{last - 1}'
            with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=60) as r:
                data = r.read()
                if first is not None and r.status == 200: data = data[first:last]
            if first is not None and len(data) != last - first: raise IOError('cut short')
            return data
        except (OSError, http.client.HTTPException):
            if turn == 7: raise
            time.sleep(2 ** turn)


class Table:
    """A FlatBuffers table."""
    def __init__(self, b, at):
        self.b, self.at = b, at
        self.v = at - struct.unpack_from('<i', b, at)[0]
        self.n = (struct.unpack_from('<H', b, self.v)[0] - 4) // 2

    def field(self, i):
        x = struct.unpack_from('<H', b, self.v + 4 + 2 * i)[0] if i < self.n else 0
        return self.at + x if x else 0

    def number(self, i, kind='Q'):
        o = self.field(i)
        return struct.unpack_from('<' + kind, self.b, o)[0] if o else 0

    def vector(self, i):
        o = self.field(i)
        if not o: return 0, 0
        o += struct.unpack_from('<I', self.b, o)[0]
        return o + 4, struct.unpack_from('<I', self.b, o)[0]

    def text(self, i):
        o, n = self.vector(i)
        return self.b[o:o + n].decode()

    def tables(self, i):
        o, n = self.vector(i)
        return [Table(self.b, q + struct.unpack_from('<I', self.b, q)[0]) for q in range(o, o + 4 * n, 4)]

    def ids(self, i):
        o, n = self.vector(i)
        return struct.unpack_from(f'<{n}Q', self.b, o)


def parse(data):
    """chunk -> (bundle, offset, packed, size), and name -> (size, chunks)"""
    if data[:4] != b'RMAN': raise ValueError('this is not a manifest')
    offset, packed = struct.unpack_from('<II', data, 8)
    b = unpack(data[offset:offset + packed], struct.unpack_from('<I', data, 24)[0])
    top = Table(b, struct.unpack_from('<I', b, 0)[0])
    chunks, files = {}, {}
    for bundle in top.tables(0):
        who, at = bundle.number(0), 0
        for c in bundle.tables(1):
            chunks[c.number(0)] = (who, at, c.number(1, 'I'), c.number(2, 'I'))
            at += c.number(1, 'I')
    folders = {t.number(0): (t.number(1), t.text(2)) for t in top.tables(3)}
    for t in top.tables(2):
        name, where = [t.text(3)], t.number(1)
        while where in folders and folders[where][1]:
            name.append(folders[where][1])
            where = folders[where][0]
        files['/'.join(name[::-1])] = (t.number(2), t.ids(7))
    return chunks, files


def layout(chunks, ids):
    at = 0
    for c in ids:
        yield at, c
        at += chunks[c][3]


def get(manifest, folder, rule):
    keep = os.path.join(folder, '.manifest')
    os.makedirs(keep, exist_ok=True)
    now = os.path.join(keep, manifest)
    complete = now + '.complete'
    of = lambda file: open(file).read() or ONLY_PACKAGES
    if os.path.exists(complete) and of(complete) == rule: return print('The files of VALORANT are up to date.')
    if not os.path.exists(now):
        data = fetch(f'{CDN}/releases/{manifest}.manifest')
        with open(now, 'wb') as f: f.write(data)
    chunks, files = parse(open(now, 'rb').read())
    wanted = {n: f for n, f in files.items() if re.search(rule, n)}
    before = {}
    for old in glob.glob(os.path.join(keep, '*.complete')):
        c, f = parse(open(old[:-len('.complete')], 'rb').read())
        before = {n: dict(layout(c, f[n][1])) for n in wanted if n in f and re.search(of(old), n)}

    handles, needed = {}, {}
    for name, (size, ids) in wanted.items():
        path = os.path.join(folder, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        had = before.get(name, {}) if os.path.exists(path) else {}
        handles[name] = os.open(path, os.O_RDWR | os.O_CREAT, 0o644)
        os.ftruncate(handles[name], size)
        for at, c in layout(chunks, ids):
            if had.get(at) != c: needed.setdefault(chunks[c][0], {}).setdefault(chunks[c][1:], []).append((name, at))
    jobs = []
    for bundle, pieces in needed.items():
        group = []
        for p in sorted(pieces):
            if group and (p[0] - sum(group[-1][0][:2]) > 1 << 16 or p[0] + p[1] - group[0][0][0] > 8 << 20):
                jobs.append((bundle, group))
                group = []
            group.append((p, pieces[p]))
        jobs.append((bundle, group))
    progress = now + '.progress'
    done = set(open(progress).read().split()) if os.path.exists(progress) else set()
    jobs = [(b, g, hashlib.md5(repr((b, g)).encode()).hexdigest()) for b, g in jobs]
    jobs = [j for j in jobs if j[2] not in done]
    total = sum(p[1] for _, g, _ in jobs for p, _ in g)
    print(f'{total / 1e9:.1f} GB to download', flush=True)
    log, lock, came, stop = open(progress, 'a'), threading.Lock(), [0], threading.Event()

    def work(job):
        if stop.is_set(): return
        bundle, group, name = job
        first, last = group[0][0][0], sum(group[-1][0][:2])
        data = fetch(f'{CDN}/bundles/{bundle:016X}.bundle', first, last)
        for (at, packed, size), places in group:
            piece = unpack(data[at - first:at - first + packed], size)
            for file, where in places:
                if os.pwrite(handles[file], piece, where) != size: raise IOError('no space left on the disk')
        with lock:
            came[0] += sum(p[1] for p, _ in group)
            log.write(name + '\n')
            log.flush()

    with ThreadPoolExecutor(16) as pool:
        going, start, said = [pool.submit(work, j) for j in jobs], time.time(), 0
        try:
            while not all(g.done() for g in going):
                if any(g.done() and g.exception() for g in going): break
                time.sleep(.5)
                if time.time() - said > 5:
                    said = time.time()
                    print(f'  {came[0] / 1e9:5.1f} of {total / 1e9:.1f} GB, {came[0] / 1e6 / (said - start):.0f} MB/s', flush=True)
        finally:
            stop.set() if not all(g.done() for g in going) else None
    for g in going: g.result()
    for h in handles.values(): os.close(h)
    for old in os.listdir(keep):
        if old not in (manifest, manifest + '.complete'): os.remove(os.path.join(keep, old))
    with open(complete, 'w') as f: f.write(rule)
    print('The files of VALORANT are ready.')


if __name__ == '__main__':
    if len(sys.argv) < 3 or sys.argv[2] not in ('list', 'get') or not re.fullmatch('[0-9A-F]{16}', sys.argv[1]): sys.exit(__doc__ or 'see the top of this file')
    if sys.argv[2] == 'get': get(sys.argv[1], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else PACKAGES)
    else:
        rule = sys.argv[3] if len(sys.argv) > 3 else PACKAGES
        chosen = {n: f for n, f in parse(fetch(f'{CDN}/releases/{sys.argv[1]}.manifest'))[1].items() if re.search(rule, n)}
        for n in sorted(chosen): print(f'{chosen[n][0] / 1e6:10.1f} MB  {n}')
        print(f'{sum(f[0] for f in chosen.values()) / 1e9:10.1f} GB in all')
