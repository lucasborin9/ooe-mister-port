#!/usr/bin/env python3
"""Writes the library names into decomp/config: libnames_manual_ooe.txt first, then what dosmatch.py matched and checked
against PoR and DoS (5 instructions or more: shorter ones match by chance), then libalign.py's exact or manual-grade
ones. Only func_ names, and names an earlier run of this script gave, are replaced: run it on dsd's own config.

    apply_ooe.py <config/arm9> <work dir> <asm dir>"""
import collections, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dosmatch
cfg, w, asm = sys.argv[1:4]
F = dosmatch.load(asm)
size = {(f["module"], f["addr"]): len(f["ins"]) for f in F.values()}
names, used, why = {}, {}, collections.Counter()
def add(mod, a, n, tag):
    if (mod, a) in names or n in used or re.match(r"(sub|func|_dsd)_", n): return
    names[mod, a] = n; used[n] = a; why[tag] += 1
def module(a):
    return "itcm" if 0x01ff8000 <= a < 0x02000000 else "main" if a < 0x021dd280 else "ov039"
for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "libnames_manual_ooe.txt")):
    p = l.split("#")[0].split()
    if p:
        m, a = p[0].split(":") if ":" in p[0] else ("main", p[0]); add(m, int(a, 16), p[1], "by hand")
manual = set(names)
for g in ("por", "dos"):
    for l in open(f"{w}/{g}-names.txt"):
        p = l.split(); a = int(p[0], 16); m = module(a)
        if p[6] == "ok" and size.get((m, a), 0) >= 5: add(m, a, p[1], f"{g}: {p[2]}")
for x in "AB":
    for l in open(f"{w}/align-{x}.txt"):
        p = l.split(); a = int(p[0], 16)
        if p[6] == "ok" and size.get(("main", a), 0) >= 5 and (p[2] in ("exact", "unique") or p[2] == "asm" and float(p[3]) >= 5.6): add("main", a, p[1], f"pokediamond: {p[2]}")
done = 0
for d, _, fs in os.walk(cfg):
    if "symbols.txt" not in fs: continue
    m = os.path.basename(d); m = "main" if m == "arm9" else m
    out = []
    for l in open(os.path.join(d, "symbols.txt")):
        q = re.match(r"(\S+)( kind:function\S* addr:(0x\w+).*)", l, re.S)
        n = names.get((m, int(q[3], 16))) if q else None
        if n and q[1].startswith("func_"): l = n + q[2]; done += 1
        out.append(l)
    open(os.path.join(d, "symbols.txt"), "w", newline="\n").writelines(out)
print(f"named {done} functions; evidence: {dict(why)}")
