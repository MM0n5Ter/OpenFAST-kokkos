#!/bin/bash
# Run l0_wc once: full log to $2, one verdict line to stdout. Gates: the program's own verdict (bitwise, NaN = NaN)
# and FakeGroundEffect's printed warnings, identical on all four sides of every ground case.
set -u
bin=$1; log=$2
"$bin" > "$log" 2>&1; rc=$?
python3 - "$log" "$rc" <<'PY'
import sys, collections
log, rc = sys.argv[1], int(sys.argv[2])
blocks = collections.defaultdict(dict); cur = None
for line in open(log, errors='replace'):
    if line.startswith('@@G '):
        _, c, s = line.split(); cur = (c, s); blocks[c][s] = []
    elif line.startswith(('L0 ', 'ops:', 'ref vs', 'strict', 'fast', 'DIFF', ' Using', '***')) or 'Kokkos' in line or 'OFK_MODE' in line or 'ofk' in line:
        cur = None
    elif cur is not None:
        blocks[cur[0]][cur[1]].append(line.strip())
bad = [c for c, d in blocks.items() if len({tuple(v) for v in d.values()}) != 1 or len(d) != 4]
warned = sum(1 for d in blocks.values() if any(d.get('0', [])))
verdict = [l.strip() for l in open(log, errors='replace') if l.startswith('L0 VERDICT')]
ok = rc == 0 and verdict == ['L0 VERDICT: PASS'] and not bad and len(blocks) > 0
summ = [l.strip() for l in open(log, errors='replace') if l.startswith(('L0 wake', 'strict', 'fast', 'ref vs'))]
print(('PASS' if ok else 'FAIL') + f": {log}: rc={rc} {' | '.join(summ)} | ground cases {len(blocks)} (with warnings {warned}), stdout differing {len(bad)}")
sys.exit(0 if ok else 1)
PY
