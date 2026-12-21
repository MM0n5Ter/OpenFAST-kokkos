"""Summarize the existing Job 4 evidence without starting any solver."""
from collections import defaultdict
from pathlib import Path
from statistics import median
import csv
import re

root = Path(__file__).resolve().parents[1]
notes = root/'notes'
names = re.findall(r'\[(aerodyn-[a-z0-9-]+)-placement.md\]', (notes/'README.md').read_text())
names = names[names.index('aerodyn-setoutparam'):names.index('aerodyn-nodal-frame')+1]
if len(names) != 23 or len(set(names)) != 23:
    raise ValueError('Job 4 inventory changed. Review the unit scope first.')


def rows(path):
    with path.open(newline='') as stream:
        return list(csv.DictReader(stream))


def require(condition, path):
    if not condition:
        raise ValueError(f'Check the archived evidence in {path}')


lines = ['''# Job 4 CPU review · 2026-12-19

The worktree at 7334d62 includes three previously integrated units and twenty additional units under review. The tests use OpenFAST 12fa3fc. The table describes results at each stage. A [separate clean Windows build](../tests/aerodyn-nodal-frame/unit.md#clean-windows-release-integration--2026-12-19) passed the selected local CPU gates with all 23 units together.

[Clean R6](../tests/aerodyn-nodal-frame/clean-r6.csv) passed 17/17 per mode with no reuse. All 25 payloads per mode matched the incremental build. Against the pin, strict matched 25/25 and fast matched 19/25. R7 reproduced all six incremental hash records.

## Earlier regression suites

Each row reports a separate historical comparison. A shared failure means the pin and overlay both failed the same test after verification. The unit cards describe subsequent fixes and retries.

| Unit | Procedure | Both passed | Shared failures | New failures |
|---:|---|---:|---:|---:|''']
details = []
for i,name in enumerate(names,1):
    d = root/'tests'/name
    card = (d/'unit.md').read_text()
    require(card and (notes/(name+'-placement.md')).exists(),d)
    label = f'[{name[8:]}](../tests/{name}/unit.md)'
    link = f'../tests/{name}/'
    if i<=3:
        rs = rows(d/'phase3-results.csv')
        require(len(rs)==len({r['test'] for r in rs})==209,d)
        pairs = [(r['pin_verified'],r['overlay_verified']) for r in rs]
        require(set(pairs)=={('passed','passed'),('failure','failure')},d)
        passed = pairs.count(('passed','passed'))
        lines.append(f'| {i} | {label} | [{passed}/{len(rs)}]({link}phase3-results.csv) | {len(rs)-passed} | 0 |')
        continue
    if i==4:
        lines.append('''
## Local CPU stages

R6 lists cases per mode and includes verified reuse. The strict and fast columns count matching saved output files against the pin. R7 checks repeated outputs within each mode across one, one and four threads. The final column gives the largest paired median of overlay time divided by pin time across the recorded decks. The P4 limit is 1.10. Individual pairs can exceed it.

| Unit | Unit card | R6 per mode | Reused | Strict | Fast | R7 | Largest median |
|---:|---|---:|---:|---:|---:|---|---:|''')
    rs = rows(d/'cpu-r6.csv')
    require(len(rs)==len({r['test'] for r in rs})==17,d)
    require(all(r['pin']=='pass' and r['strict']==r['fast'] and
                r['strict'] in ('pass','reused-pass') for r in rs),d)
    if i==23:
        clean = rows(d/'clean-r6.csv')
        require(clean==[dict(r,strict='pass',fast='pass') for r in rs],d/'clean-r6.csv')
    reuse = sum(r['strict']=='reused-pass' for r in rs)
    def total(key):
        return sum(int(r[key]) for r in rs)
    files,strict,fast = map(total,('saved_files','strict_match','fast_match') if i==4
                            else ('files','strict_matches_pin','fast_matches_pin'))
    require(files==strict and files-fast==6,d)
    if i==4:
        require('All six runs emitted the fallback notice' in card,d)
        r7 = f'[VTK]({link}unit.md#r7-with-a-real-default-blade)'
    else:
        runs = rows(d/'cpu-r7.csv')
        require(len(runs)==6,d)
        for mode in ['strict','fast']:
            group = [r for r in runs if r['mode']==mode]
            require(sorted(int(r['threads']) for r in group)==[1,1,4],d)
            for key in ['l0_sha256','binary_sha256','text_sha256']:
                hashes = {r[key] for r in group}
                require(len(hashes)==1 and re.fullmatch('[0-9a-f]{64}',hashes.pop()),d)
        r7 = f'[stable]({link}cpu-r7.csv)'
    groups = defaultdict(list)
    for fn in d.glob('*-pairs.csv'):
        for r in rows(fn):
            groups[fn.name,r['case']].append(float(r['ratio']))
    med,fn,case = max((median(v),fn,case) for (fn,case),v in groups.items())
    require(med<=1.10,d)
    lines.append(f'| {i} | {label} | [17/17]({link}cpu-r6.csv) | {reuse} | {strict}/{files} | {fast}/{files} | {r7} | [{med:.4f}]({link}{fn}) |')
    details.extend((i,k,c,len(v),median(v),sum(x>1.10 for x in v)) for (k,c),v in groups.items())

lines.append('''
## Interpretation and open checks

- R6 pass status and byte equality measure different things. Fast retains six differences from the pin in the selected files at each stage. The [final unit](../tests/aerodyn-nodal-frame/unit.md) matched the preceding stage in both modes. Benchmark 2 uses its own cases and [numeric comparisons](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/cylinder/report/README.md).
- [GNU debug arithmetic](../tests/aerodyn-rotor-loads/unit.md#gnu-debug-arithmetic-check--2026-12-19) matched the Release stream on 408 load cases with -O0 -g -ffrontend-optimize. Plain -O0 still differs when GNU dispatches MATMUL to the runtime.
- [Third-blade output](../tests/aerodyn-nodal-frame/blade3.csv) matched all 612 strict values on Windows. The [trigonometry reference](../tests/aerodyn-nodal-frame/trig-rounding.csv) locates a one-ULP sine difference between the original Windows and Linux builds at the sampled azimuth. Cross-host equality remains open.
- Review the scope of R2 coverage on each card. [Unit 23](../tests/aerodyn-nodal-frame/unit.md#dispatch-guard-and-isolated-p1-2026-12-20) covers the remaining dispatch edge synthetically. Its isolated three-blade median port/pin time ratio is 1.0553. Solver P2, scaled validation, merged-tree verification and CUDA remain open. The [OpenMP tower check](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/cylinder/staged/README.md) ran on CPU.
- Before integration, keep the two new kernel sources with the CMake changes and Fortran interfaces. Review the BEMT threshold correction separately from the output work. Keep the Benchmark 2 decks, solver archives and analysis scripts together. Exclude ignored build trees and preserve the frozen dependency.

Regenerate with `python scripts/job4-review.py`. The table below preserves each timing group and the number of individual pairs above 1.10.

| Unit | Timing file | Case | Pairs | Median | Above 1.10 |
|---:|---|---|---:|---:|---:|''')
for i,k,c,n,m,high in sorted(details):
    lines.append(f'| {i} | [{k}](../tests/{names[i-1]}/{k}) | {c} | {n} | {m:.4f} | {high} |')
(notes/'job4-review.md').write_text('\n'.join(lines)+'\n')
print(len(names),'units,',len(details),'timing groups,',sum(v[3] for v in details),'pairs')
