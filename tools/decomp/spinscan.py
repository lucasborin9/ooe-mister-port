#!/usr/bin/env python3
"""Loops that wait: a backward branch whose body calls nothing, stores nothing and reloads the same memory each round.
On the host each needs a proper wait if it is ever reached (see docs/decomp-notes.md).   spinscan.py <asm dir>"""
import glob, re, sys
INS = re.compile(r'^\s+([a-z][\w.]*)\s*(.*)$')
for fn in sorted(glob.glob(sys.argv[1] + '/*.s')):
    func, body, labels = None, [], {}
    def scan():
        for i, (op, args) in enumerate(body):
            if not re.fullmatch(r'b(eq|ne|cs|cc|hs|lo|mi|pl|hi|ls|ge|lt|gt|le)?', op): continue
            t = labels.get(args.strip())
            if t is None or t > i: continue
            loop = body[t:i + 1]
            if len(loop) > 24 or any(re.match(r'(bl|blx|bx|str|stm|push|pop|mcr|svc|swi|swp)', o) and not re.match(r'(bls|blt|ble|blo)$', o) for o, _ in loop): continue
            loads = [(o, a) for o, a in loop if o.startswith('ldr') and '.L_' not in a]
            if not loads: continue
            # a loop that moves on changes a base register by adding to itself or by writeback
            moves = any(re.search(r'\], ', a) or a.endswith('!') for _, a in loads) or \
                any(re.match(r'(adds?|subs?|add|sub)', o) and len(a.split(',')) > 2 and a.split(',')[0].strip() == a.split(',')[1].strip() for o, a in loop)
            if not moves: print(fn.split('/')[-1][9:-2], func, 'loop of', len(loop), ':', '; '.join(' '.join(x) for x in loop))
    for l in open(fn):
        m = re.match(r'^([A-Za-z_]\w*): ; 0x(\w+)', l)
        if m: scan(); func, body, labels = m[1], [], {}; continue
        m = re.match(r'^(\.L_\w+):', l)
        if m: labels[m[1]] = len(body); continue
        m = INS.match(l)
        if m and not l.lstrip().startswith('.'): body.append((m[1], m[2].strip()))
    scan()
