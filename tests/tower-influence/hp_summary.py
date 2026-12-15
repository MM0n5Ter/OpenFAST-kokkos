#!/usr/bin/env python3
"""Summarise hostperf.sbatch times.tsv: per case and variant median [min-max] (n), load; each old/new variant against
its pin variant (same tag with old/new -> pin): ratio of medians and whether the distributions are separated."""
import statistics as st, sys
from collections import defaultdict
t, load, cases, tags = defaultdict(list), defaultdict(list), [], []
for line in open(sys.argv[1]):
    c, v, r, s, l = line.split('\t')
    t[c, v].append(float(s)); load[c, v].append(float(l))
    if c not in cases: cases.append(c)
    if v not in tags: tags.append(v)
for c in cases:
    for v in tags:
        x = sorted(t.get((c, v), []))
        if not x: continue
        msg = f'HP {c:20s} {v:10s} median {st.median(x):8.3f} [{x[0]:.3f}-{x[-1]:.3f}] n={len(x)} load~{st.median(load[c, v]):.1f}'
        p = v.replace('new', 'pin').replace('old', 'pin')
        y = sorted(t.get((c, p), []))
        if p != v and y:
            verdict = ('faster, separated' if x[-1] < y[0] else 'slower, separated' if x[0] > y[-1] else 'not distinguishable (overlap)')
            msg += f' | vs {p}: {100 * (st.median(x) / st.median(y) - 1):+.1f}% ({verdict})'
        print(msg)
