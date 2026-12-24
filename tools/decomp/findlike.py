#!/usr/bin/env python3
"""The functions of one game most like given ones of another, by blanked instructions, wherever they lie.
    findlike.py <asm dir> <other game's asm dir> <address> ... [-n 3]"""
import collections, difflib, multiprocessing, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dosmatch
args = sys.argv[1:]; top = 3
if "-n" in args: i = args.index("-n"); top = int(args[i + 1]); del args[i:i + 2]
P, D = dosmatch.load(args[0]), dosmatch.load(args[1])
def one(a):
    f = [x for x in D.values() if x["addr"] == int(a, 16)][0]; x = f["ins"]; best = []
    cx = collections.Counter(x)
    for n, g in P.items():
        y = g["ins"]
        if not y or not 0.4 <= len(x) / len(y) <= 2.5: continue
        if 2 * sum((cx & collections.Counter(y)).values()) / (len(x) + len(y)) < 0.35: continue
        best.append((difflib.SequenceMatcher(None, x, y, autojunk=False).ratio(), g["module"], g["addr"], len(y)))
    best.sort(reverse=True)
    return f"{a} ({f['module']}, {len(x)} ins): " + ("; ".join(f"{r:.3f} {m} {q:#010x} ({l})" for r, m, q, l in best[:top]) or "nothing alike")
if __name__ == "__main__":
    with multiprocessing.Pool(min(12, len(args) - 2)) as pool:
        for r in pool.imap(one, args[2:]): print(r)
