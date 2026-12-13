import struct, random, json, sys, hashlib

SECTOR = 512
SPC = 2
CLUS = SECTOR * SPC
TOTAL_SECTORS = 262144
PART_START = 2048
PART_SECTORS = TOTAL_SECTORS - PART_START
RESERVED = 32
SRC_ELF = r"D:\_PLATFORMS\PLAYSTATION\PS2DEV\launcher\build\bin\launcher.elf"


def fat_sectors():
    n = (PART_SECTORS - RESERVED) // SPC
    return (n * 4 + 8 + SECTOR - 1) // SECTOR + 1


FATSZ = fat_sectors()
DATA_START = RESERVED + 2 * FATSZ
NCLUS = (PART_SECTORS - DATA_START) // SPC
fat = [0] * (NCLUS + 2)
fat[0] = 0x0FFFFFF8
fat[1] = 0x0FFFFFFF
data = {}
next_free = 2


def alloc(n):
    global next_free
    first = next_free
    for i in range(n):
        c = first + i
        fat[c] = c + 1 if i < n - 1 else 0x0FFFFFFF
    next_free += n
    return first


def write_chain(first, payload):
    c = first
    for i in range(0, max(len(payload), 1), CLUS):
        data[c] = payload[i:i + CLUS].ljust(CLUS, b"\0")
        c = fat[c]


def lfn_checksum(short11):
    s = 0
    for b in short11:
        s = (((s & 1) << 7) + (s >> 1) + b) & 0xFF
    return s


def make_short(name, used):
    base, _, ext = name.rpartition(".") if "." in name else (name, "", "")
    clean = lambda s: "".join(ch for ch in s.upper().replace(" ", "") if (ch.isascii() and ch.isalnum()) or ch in "_-$~!#%&")
    b, e = clean(base)[:8], clean(ext)[:3]
    simple = name.upper() == name and len(base) <= 8 and len(ext) <= 3 and " " not in name and all(ord(c) < 128 for c in name)
    cand = (b.ljust(8) + e.ljust(3))
    if simple and cand not in used:
        used.add(cand)
        return cand.encode("ascii"), False
    n = 1
    while True:
        tail = "~%d" % n
        cand = (clean(base)[:8 - len(tail)] + tail).ljust(8) + e.ljust(3)
        if cand not in used:
            used.add(cand)
            return cand.encode("ascii"), True
        n += 1


def entries_for(name, short, attr, first, size, needs_lfn):
    out = b""
    if needs_lfn:
        u = name.encode("utf-16-le")
        units = [u[i:i + 2] for i in range(0, len(u), 2)]
        units.append(b"\0\0")
        while len(units) % 13:
            units.append(b"\xff\xff")
        chunks = [units[i:i + 13] for i in range(0, len(units), 13)]
        ck = lfn_checksum(short)
        for idx in range(len(chunks), 0, -1):
            ch = chunks[idx - 1]
            seq = idx | (0x40 if idx == len(chunks) else 0)
            e = bytes([seq]) + b"".join(ch[0:5]) + bytes([0x0F, 0, ck]) + b"".join(ch[5:11]) + b"\0\0" + b"".join(ch[11:13])
            assert len(e) == 32
            out += e
    e = short + bytes([attr]) + b"\0" + b"\0" + struct.pack("<HHHHHHHI", 0x6000, 0x5A21, 0x5A21, first >> 16, 0x6000, 0x5A21, first & 0xFFFF, size)
    assert len(e) == 32
    return out + e


class Dir:
    def __init__(self, parent_first):
        self.items = []
        self.parent = parent_first
        self.first = None


manifest = {}


def build_dir(spec, parent_first, path):
    d = bytearray()
    used = set()
    files = {k: v for k, v in spec.items() if not isinstance(v, dict)}
    dirs = {k: v for k, v in spec.items() if isinstance(v, dict)}
    sub_entries = []
    entries = []
    for name, content in files.items():
        short, lfn = make_short(name, used)
        first = alloc((len(content) + CLUS - 1) // CLUS) if content else 0
        if content:
            write_chain(first, content)
        manifest[(path + "/" + name).lstrip("/")] = hashlib.sha256(content).hexdigest()
        entries.append(entries_for(name, short, 0x20, first, len(content), lfn))
    # reserve the directory cluster count first
    dirinfo = []
    for name, sub in dirs.items():
        dirinfo.append((name, sub))
    # compute own size after creating children (need children first clusters)
    child_entries = []
    for name, sub in dirinfo:
        short, lfn = make_short(name, used)
        first = None
        child_entries.append((name, short, lfn, sub))
    return entries, child_entries


def make_dir(spec, parent_first, path, is_root=False):
    used = set()
    est = 64 + sum(32 * (((len(n) + 13) // 13) + 1) for n in spec)
    ncl = max(1, (est + CLUS - 1) // CLUS)
    first = alloc(ncl)
    ents = []
    kid_ents = []
    for name, content in spec.items():
        short, lfn = make_short(name, used)
        if isinstance(content, dict):
            kid_ents.append((name, short, lfn, content))
            continue
        f = alloc((len(content) + CLUS - 1) // CLUS) if content else 0
        if content:
            write_chain(f, content)
        manifest[(path + "/" + name).lstrip("/")] = hashlib.sha256(content).hexdigest()
        ents.append(entries_for(name, short, 0x20, f, len(content), lfn))
    body = b""
    if not is_root:
        body += (b".          " + bytes([0x10, 0, 0]) + struct.pack("<HHHHHHHI", 0, 0x5A21, 0x5A21, first >> 16, 0x6000, 0x5A21, first & 0xFFFF, 0))
        body += (b"..         " + bytes([0x10, 0, 0]) + struct.pack("<HHHHHHHI", 0, 0x5A21, 0x5A21, parent_first >> 16, 0x6000, 0x5A21, parent_first & 0xFFFF, 0))
    body += b"".join(ents)
    manifest[path.lstrip("/") + "/"] = "dir"
    for name, short, lfn, content in kid_ents:
        cfirst = make_dir(content, first, path + "/" + name)
        body += entries_for(name, short, 0x10, cfirst, 0, lfn)
    assert len(body) <= ncl * CLUS, (path, len(body), ncl)
    write_chain(first, body)
    return first


rnd = random.Random(1234)


def blob(n):
    return bytes(rnd.getrandbits(8) for _ in range(n))


elf = open(SRC_ELF, "rb").read()
tree = {
    "Readme.txt": b"USB test image\r\n",
    "Long Folder Name For Testing.d": {
        "A rather long file name that goes past the usual short limits.txt": b"long name content\n" * 20,
        "Mixed Case Name.TXT": b"mixed\n",
        "Caf\u00e9 \u00dcber.txt": b"unicode name\n",
        "x.bin": blob(5000),
    },
    "APPS": {"Test": {"test.elf": elf}},
    "Music Collection": {"track one.dat": blob(70000), "track two.dat": blob(33000)},
    "Deep": {"Level 2": {"Level 3": {"Level 4": {"Level 5 Folder": {"deep file.txt": b"deep content\n", "deep2.bin": blob(12345)}}}}},
    "Work": {"copyme.bin": blob(200000), "deleteme.txt": b"delete this file\n", "renameme.txt": b"rename this file\n", "keep.txt": b"keep\n"},
    "Big": {"big_1_5MB.bin": blob(1572864 + 777)},
}
tree.update({"File %02d with a moderately long name.txt" % i: b"f%d\n" % i for i in range(1, 31)})

root_first = make_dir(tree, 0, "", is_root=True)
assert root_first == 2

# boot sector
bs = bytearray(SECTOR)
bs[0:3] = b"\xEB\x58\x90"
bs[3:11] = b"MSWIN4.1"
struct.pack_into("<HBHBHHBHHHII", bs, 11, SECTOR, SPC, RESERVED, 2, 0, 0, 0xF8, 0, 63, 255, PART_START, PART_SECTORS)
struct.pack_into("<IHHIHH", bs, 36, FATSZ, 0, 0, 2, 1, 6)
bs[64] = 0x80
bs[66] = 0x29
struct.pack_into("<I", bs, 67, 0x1234ABCD)
bs[71:82] = b"USBTEST    "
bs[82:90] = b"FAT32   "
bs[510:512] = b"\x55\xAA"
free = NCLUS - (next_free - 2)
fsi = bytearray(SECTOR)
struct.pack_into("<I", fsi, 0, 0x41615252)
struct.pack_into("<III", fsi, 484, 0x61417272, free, next_free)
fsi[510:512] = b"\x55\xAA"

img = bytearray(TOTAL_SECTORS * SECTOR)
mbr = bytearray(SECTOR)
mbr[446:462] = bytes([0x80, 0xFE, 0xFF, 0xFF, 0x0C, 0xFE, 0xFF, 0xFF]) + struct.pack("<II", PART_START, PART_SECTORS)
mbr[510:512] = b"\x55\xAA"
img[0:SECTOR] = mbr
base = PART_START * SECTOR
img[base:base + SECTOR] = bs
img[base + SECTOR:base + 2 * SECTOR] = fsi
img[base + 6 * SECTOR:base + 7 * SECTOR] = bs
img[base + 7 * SECTOR:base + 8 * SECTOR] = fsi
fatbytes = struct.pack("<%dI" % len(fat), *fat)
for k in range(2):
    off = base + (RESERVED + k * FATSZ) * SECTOR
    img[off:off + len(fatbytes)] = fatbytes
for c, blk in data.items():
    off = base + (DATA_START + (c - 2) * SPC) * SECTOR
    img[off:off + CLUS] = blk
open(sys.argv[1], "wb").write(img)
json.dump(manifest, open(sys.argv[2], "w"), indent=1)
print("clusters", NCLUS, "used", next_free - 2, "fatsz", FATSZ, "files", len(manifest))
