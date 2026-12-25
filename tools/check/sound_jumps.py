#!/usr/bin/env python3
"""Crackles in a sound dump (NITROSDK_PC_AUDIO_DUMP): jumps between samples far above the sound around them, for each second,
and the commonest distances between them: a fault in a stream repeats at its block or at the driver's period (171 samples).

    sound_jumps.py <file.raw> ..."""
import sys, array, collections
for f in sys.argv[1:]:
    a = array.array('h'); a.frombytes(open(f,'rb').read()); x = a[0::2]; n = len(x); R = 32768
    d = [abs(x[i]-x[i-1]) for i in range(1,n)]
    s = [0]
    for v in d: s.append(s[-1]+v)
    per = collections.Counter(); at = []
    for i in range(40, n-42):
        v = d[i]
        if v > 300:
            m = (s[i-2]-s[i-34] + s[i+35]-s[i+3])/64
            if v > 6*m and v >= d[i-1] and v >= d[i+1]: per[i//R]+=1; at.append(i)
    gaps = collections.Counter(b-a for a,b in zip(at,at[1:]))
    print(f, f"{n/R:.0f}s, {len(at)} jumps; per second:", ' '.join(str(per[k]) for k in range(n//R)))
    print("   most common distances:", gaps.most_common(5))
