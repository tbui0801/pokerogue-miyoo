#!/usr/bin/env python3
"""prof.py <file> [min frame ms]: what the slow frames of a PKR_PROF run spent their time on"""
import sys, collections
lim = float(sys.argv[2]) if len(sys.argv) > 2 else 150; rows = []; n = 0; first = True
def short(f): return f.split('@')[0] + '@' + ':'.join(f.split(':')[1:2])
def show(title, rows):
    tot = sum(m for m, _ in rows); own = collections.Counter(); inc = collections.Counter()
    for m, s in rows:
        fs = [short(f) for f in s.split(';')]; own[fs[-1]] += m
        for f in set(fs): inc[f] += m
    print(f"== {title}, sampled {tot:.0f} ms"); print("  incl:", ", ".join(f"{k} {v:.0f}" for k, v in inc.most_common(26))); print("  own: ", ", ".join(f"{k} {v:.0f}" for k, v in own.most_common(12)))
for l in open(sys.argv[1], errors="replace"):
    a, _, b = l.rstrip("\n").partition(" ")
    if a == "FRAME":
        n += 1
        if float(b) >= lim or first: show(f"frame {n}: {b} ms" + (" (with start-up)" if first else ""), rows)
        rows = []; first = False
    else:
        try: rows.append((float(a), b))
        except ValueError: pass
