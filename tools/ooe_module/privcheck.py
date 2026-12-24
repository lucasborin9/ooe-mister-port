#!/usr/bin/env python3
"""Whether each function with an instruction that a Linux program can't run (CP15, a BIOS call, swp) is patched away.
    privcheck.py <asm dir> <glue.txt>"""
import glob, re, sys
patched = {int(m[1], 16) & ~1 for m in re.finditer(r" 0x(\w+) ->", open(sys.argv[2]).read())}
# Never run: crt0 and what it calls (the module stands in), the interrupt and exception handlers, the reset in ITCM
NOT_RUN = {0x02000800, 0x02000970, 0x02000a1c, 0x02000ab0}
left = {}
for fn in glob.glob(sys.argv[1] + "/*.s"):
    for l in open(fn):
        m = re.match(r"^[A-Za-z_]\w*: ; 0x(\w+)", l)
        if m: at = int(m[1], 16)
        elif re.match(r"\s+(mcr|mrc|mcrr|mrrc|svc|swi|swpb?|cps\w*)\b", l) and at not in patched | NOT_RUN: left.setdefault(at, set()).add(l.strip())
for a, s in sorted(left.items()): print(f"NOT PATCHED {a:#010x}: {'; '.join(sorted(s))}")
print(f"privileged instructions: {len(left)} functions left unpatched")
