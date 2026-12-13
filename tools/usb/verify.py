import struct, sys, hashlib, json

def load(path):
    f = open(path, "rb").read()
    mbr = f[:512]
    assert mbr[510:512] == b"\x55\xAA", "mbr sig"
    ptype = mbr[446 + 4]
    lba, cnt = struct.unpack_from("<II", mbr, 446 + 8)
    base = lba * 512
    bs = f[base:base + 512]
    bps, spc, rsv, nfats = struct.unpack_from("<HBHB", bs, 11)
    fatsz, = struct.unpack_from("<I", bs, 36)
    root, = struct.unpack_from("<I", bs, 44)
    tot, = struct.unpack_from("<I", bs, 32)
    problems = []
    if bs[510:512] != b"\x55\xAA": problems.append("bs sig")
    data_start = rsv + nfats * fatsz
    ncl = (tot - data_start) // spc
    fats = []
    for k in range(nfats):
        off = base + (rsv + k * fatsz) * bps
        fats.append(struct.unpack_from("<%dI" % (ncl + 2), f, off))
    if nfats > 1 and fats[0] != fats[1]: problems.append("FAT copies differ")
    fat = [x & 0x0FFFFFFF for x in fats[0]]
    cl = bps * spc
    def chain(c):
        out = []
        seen = set()
        while 2 <= c < 0x0FFFFFF8:
            if c in seen: problems.append("loop at %d" % c); break
            seen.add(c); out.append(c); c = fat[c]
        return out
    def read(chn):
        return b"".join(f[base + (data_start + (c - 2) * spc) * bps: base + (data_start + (c - 2) * spc) * bps + cl] for c in chn)
    claimed = {}
    result = {}
    def ck(s):
        r = 0
        for b in s: r = (((r & 1) << 7) + (r >> 1) + b) & 0xFF
        return r
    def walk(first, path):
        chn = chain(first)
        for c in chn:
            if c in claimed: problems.append("cross-linked %d (%s vs %s)" % (c, claimed[c], path))
            claimed[c] = path
        d = read(chn)
        lfn = []
        for i in range(0, len(d), 32):
            e = d[i:i + 32]
            if e[0] == 0: break
            if e[0] == 0xE5: lfn = []; continue
            attr = e[11]
            if attr == 0x0F:
                lfn.append(e); continue
            if attr & 0x08: lfn = []; continue
            short = e[:11]
            name = None
            if lfn:
                parts = []
                orders = [x[0] & 0x3F for x in lfn]
                if orders != sorted(orders, reverse=True) or orders[-1] != 1: problems.append("lfn order in %s" % path)
                for x in lfn:
                    if x[13] != ck(short): problems.append("lfn checksum in %s" % path)
                for x in reversed(lfn):
                    parts.append(x[1:11] + x[14:26] + x[28:32])
                raw = b"".join(parts)
                u = [raw[j:j + 2] for j in range(0, len(raw), 2)]
                out = []
                for q in u:
                    if q == b"\0\0": break
                    out.append(q)
                name = b"".join(out).decode("utf-16-le")
            else:
                base = short[:8].decode("cp437").rstrip(); ext = short[8:].decode("cp437").rstrip()
                if e[12] & 0x08: base = base.lower()
                if e[12] & 0x10: ext = ext.lower()
                name = base + ("." + ext if ext else "")
            lfn = []
            if name in (".", ".."): continue
            hi, = struct.unpack_from("<H", e, 20); lo, = struct.unpack_from("<H", e, 26)
            fc = (hi << 16) | lo
            size, = struct.unpack_from("<I", e, 28)
            p = path + name
            if attr & 0x10:
                result[p + "/"] = "dir"
                walk(fc, p + "/")
            else:
                ch = chain(fc) if fc else []
                for c in ch:
                    if c in claimed: problems.append("cross-linked %d (%s vs %s)" % (c, claimed[c], p))
                    claimed[c] = p
                if len(ch) * cl < size or (size and len(ch) != (size + cl - 1) // cl): problems.append("chain/size mismatch %s" % p)
                payload = read(ch)[:size]
                result[p] = hashlib.sha256(payload).hexdigest()
    walk(root, "")
    used = sum(1 for i in range(2, ncl + 2) if fat[i])
    if used != len(claimed): problems.append("fat used %d != reachable %d" % (used, len(claimed)))
    return result, problems, ptype

if __name__ == "__main__":
    img = sys.argv[1]
    res, prob, pt = load(img)
    print("partition type 0x%02x, entries %d, problems: %s" % (pt, len(res), prob or "none"))
    if len(sys.argv) > 2:
        exp = json.load(open(sys.argv[2]))
        exp = {k: v for k, v in exp.items() if k}
        for k in sorted(set(exp) | set(res)):
            if exp.get(k) != res.get(k):
                print("DIFF", repr(k), "expected", (exp.get(k) or "-")[:12], "got", (res.get(k) or "-")[:12])
        print("compare done")
