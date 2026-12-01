"""Pack anti-aliased RGBA animation frames into a TPK3 premium character pack.

The format is documented in premium.h. Pillow only.

    from pack_tpk3 import pack
    stats = pack(acts, dex=1, out="q001.bin")

acts: list of dict(id, loop, anchor=(x, y), frames=[(PIL RGBA image, ms), ...])
All frames of one act must share one canvas size; `anchor` is the canvas
pixel that the firmware places on (x, ground). Identical frames (same image
object or same pixels) are stored once.
"""
import os
import struct
from PIL import Image

OPAQUE_COLORS = 195
EDGE_COLORS = 5
ALPHA_LEVELS = [10, 20, 32, 45, 60, 78, 98, 120, 145, 172, 200, 228]   # dense at the low end: soft shadows
CLEAR_BELOW = 6
OPAQUE_FROM = 244


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def _chain(flat):
    """Order colours along a nearest-neighbour chain from the darkest, so a
    smooth gradient in the art becomes small steps between indices."""
    cols = [tuple(flat[i * 3:i * 3 + 3]) for i in range(len(flat) // 3)]
    d = lambda a, b: 2 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 3 * (a[2] - b[2]) ** 2
    left = list(range(len(cols)))
    cur = min(left, key=lambda i: sum(cols[i]))
    order = [cur]
    left.remove(cur)
    while left:
        cur = min(left, key=lambda i: d(cols[i], cols[order[-1]]))
        order.append(cur)
        left.remove(cur)
    return [v for i in order for v in cols[i]]


def _palette(frames):
    """Build the shared palette from every distinct frame."""
    opaque_px, edge_px = [], []
    for im in frames:
        data = list(im.getdata())
        step = max(1, len(data) // 20000)
        for (r, g, b, a) in data[::step]:
            if a >= OPAQUE_FROM:
                opaque_px.append((r, g, b))
            elif a >= CLEAR_BELOW:
                edge_px.append((r, g, b))
    mont = Image.new("RGB", (len(opaque_px), 1))
    mont.putdata(opaque_px)
    q = mont.quantize(colors=OPAQUE_COLORS, method=Image.Quantize.MEDIANCUT, kmeans=3)
    opal = q.getpalette()[:OPAQUE_COLORS * 3]
    opal += opal[-3:] * (OPAQUE_COLORS - len(opal) // 3)
    opal = _chain(opal)
    if edge_px:
        em = Image.new("RGB", (len(edge_px), 1))
        em.putdata(edge_px)
        eq = em.quantize(colors=EDGE_COLORS, method=Image.Quantize.MEDIANCUT, kmeans=3)
        epal = eq.getpalette()[:EDGE_COLORS * 3]
    else:
        epal = []
    epal += [0, 0, 0] * (EDGE_COLORS - len(epal) // 3)
    entries = [(0, 0, 0, 0)]
    for i in range(OPAQUE_COLORS):
        entries.append((opal[i * 3], opal[i * 3 + 1], opal[i * 3 + 2], 255))
    for c in range(EDGE_COLORS):
        for a in ALPHA_LEVELS:
            entries.append((epal[c * 3], epal[c * 3 + 1], epal[c * 3 + 2], a))
    pimg = Image.new("P", (1, 1))
    pimg.putpalette(opal[:OPAQUE_COLORS * 3] + [0, 0, 0] * (256 - OPAQUE_COLORS))
    return entries, pimg, epal


def _index(im, pimg, epal):
    """RGBA frame -> list of palette indices."""
    rgb = im.convert("RGB")
    oq = list(rgb.quantize(palette=pimg, dither=Image.Dither.NONE).getdata())
    alpha = list(im.getchannel("A").getdata())
    px = list(im.getdata())
    out = [0] * len(px)
    cache = {}
    ecols = [(epal[c * 3], epal[c * 3 + 1], epal[c * 3 + 2]) for c in range(EDGE_COLORS)]
    for i, a in enumerate(alpha):
        if a < CLEAR_BELOW:
            continue
        if a >= OPAQUE_FROM:
            out[i] = 1 + min(oq[i], OPAQUE_COLORS - 1)
            continue
        r, g, b, _ = px[i]
        k = (r >> 2, g >> 2, b >> 2, a)
        v = cache.get(k)
        if v is None:
            c = min(range(EDGE_COLORS), key=lambda j: (ecols[j][0] - r) ** 2 + (ecols[j][1] - g) ** 2 + (ecols[j][2] - b) ** 2)
            l = min(range(len(ALPHA_LEVELS)), key=lambda j: abs(ALPHA_LEVELS[j] - a))
            v = 1 + OPAQUE_COLORS + c * len(ALPHA_LEVELS) + l
            cache[k] = v
        out[i] = v
    return out


MAXRUN = 32 + 65535
CLEAR, KEEP, FILL, LIT, DLEFT, UP, DUP = range(7)


def _count(op, n):
    if n <= 31:
        return bytes([(op << 5) | (n - 1)])
    return bytes([(op << 5) | 31]) + struct.pack("<H", n - 32)


def _step(a, b):
    """signed 4-bit step from b to a (mod 256), or None if it does not fit"""
    d = (a - b) & 255
    if d >= 128:
        d -= 256
    return d if -8 <= d <= 7 else None


def near_table(entries, tol=(1, 2, 1)):
    """near[a][b]: two opaque entries the panel shows as (almost) the same
    colour -- within tol steps of RGB565. Edge and clear entries are only
    ever near themselves, so silhouettes stay exact."""
    n = len(entries)
    c565 = [((r >> 3), (g >> 2), (b >> 3)) for r, g, b, a in entries]
    near = [[False] * 256 for _ in range(256)]
    for i in range(n):
        near[i][i] = True
        if entries[i][3] != 255:
            continue
        for j in range(n):
            if entries[j][3] == 255 and all(abs(c565[i][k] - c565[j][k]) <= tol[k] for k in range(3)):
                near[i][j] = True
    return near


def _encode(cur, prev, w, near):
    """Closed-loop greedy encoder. prev is the decoder's previous image (None
    for a key image). Runs may absorb opaque pixels the panel cannot tell
    apart (near); everything else is exact. Returns (stream, reconstruction)."""
    n = len(cur)
    out = bytearray([0 if prev is None else 1])
    rec = [0] * n

    def keep_len(i, cap):
        if prev is None:
            return 0
        j = i
        while j < n and j - i < cap and near[cur[j]][prev[j]] and (cur[j] == 0) == (prev[j] == 0):
            j += 1
        return j - i

    def clear_len(i, cap):
        j = i
        while j < n and j - i < cap and cur[j] == 0:
            j += 1
        return j - i

    def fill_len(i, cap):
        v = cur[i]
        if v == 0:
            return 0
        j = i
        while j < n and j - i < cap and cur[j] != 0 and near[cur[j]][v]:
            j += 1
        return j - i

    def up_len(i, cap):
        if i < w:
            return 0
        j = i
        cap = min(cap, w)          # beyond a row the source would be this run itself
        while j < n and j - i < cap:
            src = rec[j - w]
            if cur[j] == 0 or src == 0 or not near[cur[j]][src]:
                break
            j += 1
        return j - i

    def run_at(i, cap):
        best = (keep_len(i, cap), KEEP)
        c = clear_len(i, cap)
        if c > best[0]:
            best = (c, CLEAR)
        u = up_len(i, cap)
        if u > best[0]:
            best = (u, UP)
        f = fill_len(i, cap)
        if f >= 3 and f > best[0] + 1:
            best = (f, FILL)
        return best

    def nib_len(i, op, cap):
        j = i
        while j < n and j - i < cap:
            if cur[j] == 0:
                break
            if op == DLEFT:
                base = (rec[j - 1] if j - 1 < i else cur[j - 1]) if j else 0
            else:
                if j < w:
                    break
                base = rec[j - w] if j - w < i else cur[j - w]
            if _step(cur[j], base) is None:
                break
            j += 1
        return j - i

    def emit(op, cnt, payload=b""):
        out.extend(_count(op, cnt))
        out.extend(payload)

    i = 0
    while i < n:
        L, op = run_at(i, 8)
        if L >= 2 or (op == CLEAR and L >= 1):
            L = {KEEP: keep_len, CLEAR: clear_len, UP: up_len, FILL: fill_len}[op](i, MAXRUN)
            if op == KEEP:
                rec[i:i + L] = prev[i:i + L]
            elif op == CLEAR:
                pass
            elif op == FILL:
                rec[i:i + L] = [cur[i]] * L
            else:
                for k in range(i, i + L):
                    rec[k] = rec[k - w]
            emit(op, L, bytes([cur[i]]) if op == FILL else b"")
            i += L
            continue
        dl, du = nib_len(i, DLEFT, 64), nib_len(i, DUP, 64)
        if max(dl, du) >= 2:
            op = DLEFT if dl >= du else DUP
            lim = dl if op == DLEFT else du
            j = i + 1
            while j < n and j - i < lim and run_at(j, 4)[0] < 4:
                j += 1
            cnt = j - i
            nib = bytearray((cnt + 1) // 2)
            for k in range(cnt):
                at = i + k
                base = (rec[at - 1] if at else 0) if op == DLEFT else rec[at - w]
                v = _step(cur[at], base)
                rec[at] = cur[at]
                nib[k >> 1] |= (v & 15) if not (k & 1) else (v & 15) << 4
            emit(op, cnt, bytes(nib))
            i = j
            continue
        j = i + 1
        while j < n and j - i < MAXRUN and cur[j] != 0 and run_at(j, 3)[0] < 3 and max(nib_len(j, DLEFT, 3), nib_len(j, DUP, 3)) < 3:
            j += 1
        rec[i:j] = cur[i:j]
        emit(LIT, j - i, bytes(cur[i:j]))
        i = j
    return bytes(out), rec


def _decode(stream, n, prev, w):
    kind = stream[0]
    out = list(prev) if (kind == 1 and prev is not None) else [0] * n
    s, i = 1, 0
    while i < n:
        b = stream[s]; s += 1
        cnt = (b & 31) + 1
        if (b & 31) == 31:
            cnt = 32 + struct.unpack_from("<H", stream, s)[0]; s += 2
        t = b >> 5
        if t == CLEAR:
            out[i:i + cnt] = [0] * cnt
        elif t == FILL:
            out[i:i + cnt] = [stream[s]] * cnt; s += 1
        elif t == LIT:
            out[i:i + cnt] = list(stream[s:s + cnt]); s += cnt
        elif t == UP:
            for k in range(cnt):
                out[i + k] = out[i + k - w]
        elif t in (DLEFT, DUP):
            for k in range(cnt):
                nb = stream[s + (k >> 1)]
                v = (nb >> 4) if k & 1 else (nb & 15)
                if v >= 8:
                    v -= 16
                at = i + k
                base = (out[at - 1] if at else 0) if t == DLEFT else out[at - w]
                out[at] = (base + v) & 255
            s += (cnt + 1) // 2
        i += cnt
    assert s == len(stream) and i == n
    return out


def fnv1a(data):
    h = 2166136261
    for c in data:
        h ^= c
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def pack(acts, dex, out, tol=None, walk_px=None):
    """walk_px: floor (screen px) one loop of the walk clip covers; stored in header
    bytes 10-11 in tenths (0 = the firmware default, the Bulbasaur stride)."""
    if tol is None:
        tol = tuple(int(x) for x in os.environ.get("TPK3_TOL", "1,2,1").split(","))
    # distinct images, by pixel content
    uniq, uniq_key = [], {}
    for a in acts:
        a["_img"] = []
        for im, ms in a["frames"]:
            k = im.tobytes()
            if k not in uniq_key:
                uniq_key[k] = len(uniq)
                uniq.append(im)
            a["_img"].append(uniq_key[k])
    entries, pimg, epal = _palette(uniq)
    indexed = [_index(im, pimg, epal) for im in uniq]
    near = near_table(entries, tol)
    act_blobs, stats = [], []
    for a in acts:
        W, H = uniq[a["_img"][0]].size
        # union bounding box of the act's distinct images
        ids = []
        for u in a["_img"]:
            if u not in ids:
                ids.append(u)
        x0, y0, x1, y1 = W, H, 0, 0
        for u in ids:
            idx = indexed[u]
            for y in range(H):
                row = idx[y * W:(y + 1) * W]
                if any(row):
                    y0 = min(y0, y); y1 = max(y1, y + 1)
                    xs = [x for x, v in enumerate(row) if v]
                    x0 = min(x0, xs[0]); x1 = max(x1, xs[-1] + 1)
        w, h = x1 - x0, y1 - y0
        crops = []
        for u in ids:
            idx = indexed[u]
            crops.append([v for y in range(y0, y1) for v in idx[y * W + x0:y * W + x1]])
        streams, prev, keys, err = [], None, 0, 0
        for k, c in enumerate(crops):
            key, krec = _encode(c, None, w, near)
            if prev is not None:
                d, drec = _encode(c, prev, w, near)
                s, rec = (d, drec) if len(d) < 0.85 * len(key) else (key, krec)
            else:
                s, rec = key, krec
            keys += s[0] == 0
            assert _decode(s, w * h, prev, w) == rec, "round trip failed"
            assert all(near[x][y] for x, y in zip(rec, c)), "reconstruction strayed beyond tolerance"
            err += sum(1 for x, y in zip(rec, c) if x != y)
            streams.append(s)
            prev = rec
        local = {u: i for i, u in enumerate(ids)}
        ftab = b"".join(struct.pack("<BH", local[u], max(1, int(ms))) for u, (im, ms) in zip(a["_img"], a["frames"]))
        offs, o = [], 0
        for s in streams:
            offs.append(o); o += len(s)
        offs.append(o)
        body = ftab + b"".join(struct.pack("<I", x) for x in offs) + b"".join(streams)
        ax, ay = a["anchor"]
        act_blobs.append((a["id"], 1 if a["loop"] else 0, len(a["frames"]), len(ids), w, h, int(round(ax - x0)), int(round(ay - y0)), body))
        stats.append(dict(id=a["id"], frames=len(a["frames"]), images=len(ids), keys=keys, w=w, h=h, bytes=len(body), approx_px=err,
                          ms=sum(int(ms) for _, ms in a["frames"])))
    pal = b"".join(struct.pack("<HB", rgb565(r, g, b), al) for r, g, b, al in entries)
    head_len = 16 + len(pal) + 16 * len(act_blobs)
    recs, data, off = b"", b"", head_len
    for (aid, fl, nf, ni, w, h, ax, ay, body) in act_blobs:
        recs += struct.pack("<BBBBHHhhI", aid, fl, nf, ni, w, h, ax, ay, off)
        data += body
        off += len(body)
    rest = pal + recs + data
    head = b"TPK3" + struct.pack("<BBHHHI", 1, len(act_blobs), len(entries), dex, int(round((walk_px or 0) * 10)), fnv1a(rest))
    blob = head + rest
    with open(out, "wb") as f:
        f.write(blob)
    return dict(bytes=len(blob), palette=len(entries), images=len(uniq), acts=stats, max_pixels=max(s["w"] * s["h"] for s in stats))
