#!/usr/bin/env python3
"""A contact sheet of the host's BMP screenshots.  shots.py OUT.png COLS SCALE_DIVISOR shot.bmp...
Prints the order. The output holds game pictures: never into the repo."""
import struct, sys, zlib
out, cols, div = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
pics = []
for name in sys.argv[4:]:
    b = open(name, 'rb').read()
    off, = struct.unpack_from('<I', b, 10); w, h = struct.unpack_from('<ii', b, 18); bpp, = struct.unpack_from('<H', b, 28)
    n = bpp // 8; stride = (w * n + 3) & ~3; up = h > 0; h = abs(h); rows = []
    for y in range(0, h, div):
        r = b[off + ((h - 1 - y) if up else y) * stride:][:w * n]
        px = bytearray(3 * ((w + div - 1) // div))
        for c in range(3): px[c::3] = r[2 - c::n * div]
        rows.append(bytes(px))
    pics.append(rows)
gap = b'\xff\0\xff' * 2
o = []; pw = len(pics[0][0]); W = cols * (pw // 3 + 2)
for i in range(0, len(pics), cols):
    g = pics[i:i + cols]
    for y in range(len(g[0])): o.append(b'\0' + b''.join(p[y] + gap for p in g) + b'\0' * ((pw + 6) * (cols - len(g))))
    o += [b'\0' + b'\xff\0\xff' * W] * 2
c = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>2I5B', W, len(o), 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(b''.join(o), 3)) + c(b'IEND', b''))
