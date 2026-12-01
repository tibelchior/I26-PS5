# Small RGBA PNG reading and writing (no imaging library on this computer): 8-bit RGBA, not interlaced.
import struct, zlib


def read(path):
    b = open(path, "rb").read()
    pos, data, head = 8, b"", None
    while pos < len(b):
        n, tag = struct.unpack(">I4s", b[pos:pos + 8])
        if tag == b"IHDR": head = struct.unpack(">IIBBBBB", b[pos + 8:pos + 8 + n])
        if tag == b"IDAT": data += b[pos + 8:pos + 8 + n]
        pos += 12 + n
    w, h, depth, kind, _, _, interlace = head
    assert depth == 8 and kind in (2, 6) and not interlace, (path, head)
    bpp = 4 if kind == 6 else 3
    raw, stride = zlib.decompress(data), w * bpp
    out, prior = bytearray(), bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = row[i - bpp] if i >= bpp else 0
            up = prior[i]
            c = prior[i - bpp] if i >= bpp else 0
            if f == 1: row[i] = (row[i] + a) & 255
            elif f == 2: row[i] = (row[i] + up) & 255
            elif f == 3: row[i] = (row[i] + (a + up) // 2) & 255
            elif f == 4:
                p = a + up - c
                pa, pb, pc = abs(p - a), abs(p - up), abs(p - c)
                row[i] = (row[i] + (a if pa <= pb and pa <= pc else up if pb <= pc else c)) & 255
        out += row
        prior = row
    if bpp == 3:
        rgba = bytearray(b"\xff" * (w * h * 4))
        for k in range(3): rgba[k::4] = out[k::3]
        out = rgba
    return w, h, out


def write(path, w, h, rgba):
    raw = b"".join(b"\0" + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    def chunk(tag, d): return struct.pack(">I", len(d)) + tag + d + struct.pack(">I", zlib.crc32(tag + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def bleed(w, h, rgba, steps=8):
    """Colour the transparent texels from their opaque neighbours, so that no fringe of the key's colour is upscaled."""
    done = [rgba[i * 4 + 3] >= 128 for i in range(w * h)]
    for _ in range(steps):
        new = []
        for i in range(w * h):
            if done[i]: continue
            x, y = i % w, i // w
            near = [j for j, ok in ((i - 1, x > 0), (i + 1, x < w - 1), (i - w, y > 0), (i + w, y < h - 1)) if ok and done[j]]
            if near: new.append((i, [sum(rgba[j * 4 + k] for j in near) // len(near) for k in range(3)]))
        if not new: break
        for i, c in new:
            rgba[i * 4:i * 4 + 3] = bytes(c)
            done[i] = True
    return rgba
