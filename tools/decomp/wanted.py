#!/usr/bin/env python3
"""For each game function the module would patch or call (the names its object defines or needs, and extra_patches.txt's):
which naming method found it in the game, where, and whether the methods agree. Reads the work files of name_ooe.sh.

    wanted.py <partial.o nm output> <extra_patches.txt> <work dir>"""
import collections, re, sys
nmf, extraf, w = sys.argv[1:4]
want = {l.split()[0] for l in open(nmf) if len(l.split()) >= 2 and l.split()[1] in "TWU"}
want |= {l.split()[0] for l in open(extraf) if l.strip() and l[0] not in "#0" and not l.startswith("data")}
votes = collections.defaultdict(lambda: collections.defaultdict(list))
def read(f, tag, name=1, ok=6, addr=0):
    for l in open(f"{w}/{f}"):
        p = l.split()
        n = p[name]
        if n != "-": votes[n][int(p[addr], 16)].append(tag + ("" if ok is None or (len(p) > ok and p[ok] == "ok") else "?") )
read("por-names.txt", "por"); read("dos-names.txt", "dos")
for x in "AB":
    for l in open(f"{w}/align-{x}.txt"):
        p = l.split(); votes[p[1]][int(p[0], 16)].append(f"al:{p[2]}" + ("" if p[6] == "ok" else "!"))
for l in open(f"{w}/names42.txt"):
    p = l.split()
    if p[3] != "-" and len(p) > 5 and not p[5].startswith("manual"): votes[p[3]][int(p[0], 16)].append("42:" + p[5])
found = miss = 0; missing = []
for n in sorted(want):
    if n not in votes:
        missing.append(n); continue
    found += 1
    v = votes[n]; strong = [a for a, t in v.items() if any(x in ("por", "dos") for x in t)]
    mark = "OK " if len(v) == 1 and strong else "ok*" if strong else "weak" if len(v) == 1 else "CONFLICT"
    if mark != "OK ": print(f"{mark:9}{n:34}" + "; ".join(f"{a:#010x} {','.join(t)}" for a, t in v.items()))
print(f"wanted {len(want)}: found {found}, missing {len(missing)}")
print("missing:", " ".join(m for m in missing if re.match(r"(OS|MI|CARD|FS|PXI|CTRDG|WM|GX|DC|IC|SND|TP|RTC|PM|MIC|CP|SVC|DGT|MB|FX|MTX|G3|DGT|SDK|SPI)", m)))
