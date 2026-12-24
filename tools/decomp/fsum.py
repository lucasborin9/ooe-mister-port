#!/usr/bin/env python3
"""A line per function of a dsd disassembly: address, size, calls in order and literals, to read a library against its
source.    fsum.py <asm dir> <module> <from> <to> [names files: "address name ..."]
           fsum.py <asm dir> <module> <address> --code       the function's instructions"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libsplit
d, mod, lo = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
if sys.argv[4] == "--code":
    on = False
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".s") or f"@{mod}_" not in fn and fn != mod + ".s": continue
        for l in open(os.path.join(d, fn)):
            m = libsplit.FUNC_RE.match(l)
            if m: on = int(m[2], 16) == lo
            elif libsplit.END_RE.match(l): on = False
            if on: print(l.rstrip()[:90])
    sys.exit()
hi = int(sys.argv[4], 16)
names = {}
for f in sys.argv[5:]:
    for l in open(f):
        p = l.split()
        if len(p) >= 2 and p[0].startswith("0x"): names.setdefault(int(p[0], 16), p[1])
funcs, calls, words = libsplit.parse(d)
addr = {n: a for n, (a, m) in funcs.items()}
def nm(n):
    a = addr.get(n)
    return names.get(a, n.replace("func_", "f_")) if a is not None else n
L = sorted((a, n) for n, (a, m) in funcs.items() if m == mod and lo <= a < hi)
for i, (a, n) in enumerate(L):
    size = (L[i + 1][0] if i + 1 < len(L) else hi) - a
    print(f"{a:08x} {size:4x} {nm(n):28} calls {' '.join(nm(c) for c in calls.get(n, []))[:260]} | {' '.join(sorted(words.get(n, ())))[:110]}")
