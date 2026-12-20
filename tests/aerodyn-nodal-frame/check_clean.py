"""Check a fresh Windows R8 build against the saved stage 23 and pin records."""
import argparse
import csv
import hashlib
import json
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE.parent/name) for name in
                ('aerodyn-bld-nd-outs-set-out-param', 'aerodyn-set-vtk-default-blade-params')]
from run_system import BINARIES, campaign, determinism
from check_system import check
from check_api import compare, exports


def run(primary, build, previous, oracle, out, jobs):
    out.mkdir(parents=True, exist_ok=True)
    if 'api' in jobs:
        manifest = {}
        for rel in BINARIES:
            path = build/rel
            manifest[rel.as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
        for rel in BINARIES[3:]:
            compare(exports, primary/'build-bemt-full-resume/pin'/rel, build/rel)
            compare(exports, previous/'linked'/rel, build/rel)
        (out/'binaries.json').write_text(json.dumps(manifest,indent=2)+'\n')
    if 'smoke' in jobs:
        sp.run(['ctest','--test-dir',build,'--output-on-failure','--no-tests=error',
                '-R','^(ofk_types_views|ofk_ad_glue_errstat|aerodyn_utest_trapping_flags)$',
                '--output-junit',out/'smoke.xml'],check=True)
    with ThreadPoolExecutor(max_workers=3) as pool:
        pending = []
        for mode in ('strict','fast'):
            if mode in jobs:
                pending.append(pool.submit(campaign, primary, build, out/mode, mode))
        if 'det' in jobs:
            # Only the test fixture and frozen oracle are reused. No old production
            # archive is passed to the linker.
            pending.append(pool.submit(determinism, primary, build, out/'det', previous/'fixture',
                                       oracle=oracle, dump='frame.bin', binding='ofk_nodal_frame_r8',
                                       generated_cases=True))
        for task in pending:
            task.result()
    if 'compare' in jobs:
        check(primary/'build-bemt-full-resume', previous, out, out/'r6.csv', 'frame.bin')
        def records(path):
            with path.open(newline='') as f:
                return list(csv.DictReader(f))
        if records(out/'det/hashes.csv') != records(HERE/'cpu-r7.csv'):
            raise ValueError('Clean and incremental R7 hashes differ')
        print('Clean and incremental R7 hashes agree')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('primary','build','previous','oracle','out'):
        parser.add_argument(name,type=lambda p: Path(p).resolve())
    parser.add_argument('jobs',nargs='+',choices=['api','smoke','strict','fast','det','compare'])
    os.environ.update(OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', OFK_MODE='strict',
                      PYTHONDONTWRITEBYTECODE='1', PYTHONUTF8='1')
    run(**vars(parser.parse_args()))
