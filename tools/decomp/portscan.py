#!/usr/bin/env python3
"""Accesses to the DS registers the host must see (ooe_boot.c, IsPort) whose address is built in code (mov rX, #0x4000000,
then offsets), which redirecting the literals misses.   portscan.py <asm dir>"""
import glob, re, sys
def port(a):
    return 0x04000100 <= a < 0x04000110 or 0x04000240 <= a < 0x0400024a or 0x04000280 <= a < 0x040002c0 or 0x04000400 <= a < 0x04000608
hits = {}
for fn in sorted(glob.glob(sys.argv[1] + "/*.s")):
    cur, reg = None, {}
    lit = {}
    lines = open(fn).read().split("\n")
    for l in lines:
        m = re.match(r"^(\.L_\w+): \.word (0x\w+)", l)
        if m: lit[m[1]] = int(m[2], 16)
    for l in lines:
        m = re.match(r"^([A-Za-z_]\w*): ; 0x", l)
        if m: cur, reg = m[1], {}; continue
        s = l.strip()
        m = re.match(r"mov\w* (\w+), #(0x[0-9a-f]+)$", s)
        if m: reg[m[1]] = (int(m[2], 16), 1); continue
        m = re.match(r"ldr\w* (\w+), (\.L_\w+)$", s)
        if m and m[2] in lit: reg[m[1]] = (lit[m[2]], 0 if port(lit[m[2]]) else 1); continue
        m = re.match(r"(add|sub|orr)\w* (\w+), (\w+), #(0x[0-9a-f]+)$", s)
        if m and m[3] in reg and reg[m[3]][0] >= 0x04000000 and reg[m[3]][0] < 0x05000000:
            b, c = reg[m[3]]; k = int(m[4], 16)
            reg[m[2]] = (b - k if m[1] == "sub" else b + k, c); continue
        m = re.match(r"(str|ldr)(\w*) (\w+), \[(\w+)(?:, #(-?0x[0-9a-f]+))?\]", s)
        if m and m[4] in reg:
            a = reg[m[4]][0] + int(m[5] or "0", 16)
            if port(a) != (port(reg[m[4]][0]) and not reg[m[4]][1]) and 0x04000000 <= a < 0x05000000:
                hits.setdefault((fn.split("@")[1].split("_")[0], cur), []).append(f"{m[1]}{m[2]} {a:#x}")
        m = re.match(r"\w+ (\w+),", s)
        if m and not s.startswith(("str", "cmp", "tst", "push", "stm")): reg.pop(m[1], None)
for k, v in hits.items(): print(*k, "; ".join(sorted(set(v)))[:170])
print(len(hits), "functions")
