"""Verify the archived OpenMP path check against the published CPU tables."""
import csv
from pathlib import Path
import sys

from analyze import BASE, analyze, save
from dispatch import counters

root = Path(sys.argv[1])
dest = Path(sys.argv[2])
dest.mkdir(parents=True)
analyze(root,backend='OpenMP',output=dest,reused_pin=True)
for table in ('field','shadow','precision','checks'):
    name = f'report/{table}.csv'
    if (BASE/name).read_text().splitlines() != (dest/name).read_text().splitlines():
        raise ValueError(f'{name} differs from the host report')

with (dest/'report/dispatch.csv').open() as stream:
    rows = list(csv.DictReader(stream))
with (dest/'perf/perf.csv').open() as stream:
    times = {(r['case'],r['mode']):r for r in csv.DictReader(stream)}
with (dest/'report/checks.csv').open() as stream:
    checks = {(r['case'],r['mode']):r for r in csv.DictReader(stream)}
for r in rows:
    key = r['case'],r['mode']
    if int(r['calls']) != (7 if r['case'].startswith('field') else 7501):
        raise ValueError(f'Unexpected call count for {key}')
    if checks[key]['same_data']!='1':
        raise ValueError(f'Pin mismatch for {key}')
    r.update(channels=checks[key]['channels'],identical=checks[key]['identical'],
             wall_s=times[key]['wall_s'])
save(dest/'active.csv',rows)

# Reject a CPU log labelled as CUDA, missing profiling, partial dispatch
# and a mode mismatch. These checks do not execute any solver.
log = (root/'strict/field00/stdout.log').read_text(errors='replace')
for text,mode,backend in [(log,'strict','Cuda'),(log,'fast','OpenMP'),
                          (log.replace('device=7','device=6'),'strict','OpenMP'),
                          (log.replace('calls=','missing='),'strict','OpenMP')]:
    try:
        counters(text,mode,backend)
    except ValueError:
        continue
    raise ValueError('Invalid backend evidence accepted')
print('PASS: matching host tables and dispatch evidence, four invalid logs rejected')
