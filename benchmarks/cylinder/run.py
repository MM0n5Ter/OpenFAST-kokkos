"""Run matched pin/port cases in fresh directories. No shell or in-place deck edits."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import time

import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from dispatch import active, counters


def digest(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()


def verify(root):
    for line in (root/'sha256.txt').read_text().splitlines():
        expected, name = line.split('  ',1)
        if digest(root/name) != expected:
            raise ValueError(name)


def main():
    p = argparse.ArgumentParser()
    for key in ('decks','runs','pin','port'):
        p.add_argument(key,type=Path)
    p.add_argument('--cpu',required=True)
    p.add_argument('--runtime-bin', type=Path)
    p.add_argument('--tower-backend', choices=['OpenMP','Cuda'])
    p.add_argument('--gpu', help='GPU model for a CUDA run')
    p.add_argument('--reuse-host',type=Path,help='Reuse CPU pin and controls for a local OpenMP path check')
    args = p.parse_args()
    if bool(args.gpu) != (args.tower_backend=='Cuda'):
        p.error('Specify --gpu exactly for a Cuda run')
    if args.reuse_host and args.tower_backend!='OpenMP':
        p.error('Host reuse is limited to OpenMP checks')
    if args.runs.exists():
        p.error('Choose a new output directory')
    if args.runtime_bin:
        os.environ['PATH'] = str(args.runtime_bin.resolve())+os.pathsep+os.environ['PATH']
    verify(args.decks)
    cases = json.loads((args.decks/'cases.json').read_text())
    configs = {'pin':args.pin, 'strict':args.port, 'fast':args.port}
    for mode in configs:
        dest = args.runs/mode
        if args.reuse_host:
            old = args.reuse_host/mode
            verify(old)
            if digest(old/'sha256.txt') != digest(args.decks/'sha256.txt'):
                raise ValueError('Different host inputs')
        shutil.copytree(args.decks,dest)
        verify(dest)
    # Rotate process order across cases. Run one process at a time.
    for index, (case, meta) in enumerate(cases.items()):
        for j in range(3):
            mode = list(configs)[(index+j)%3]
            wd = args.runs/mode/case
            rel = ('modules/aerodyn/aerodyn_driver' if case.startswith('field')
                   else 'glue-codes/openfast/openfast')
            exe = (configs[mode]/(rel+('.exe' if os.name=='nt' else ''))).resolve()
            env = dict(OMP_NUM_THREADS='1',OPENBLAS_NUM_THREADS='1',OMP_PROC_BIND='false',
                       OFK_MODE='fast' if mode=='fast' else 'strict')
            if args.reuse_host and (mode=='pin' or not active(meta)):
                old = args.reuse_host/mode/case
                info = json.loads((old/'cmd.txt').read_text())
                if (info['cpu']!=args.cpu or info['platform']!=platform.platform()
                        or info['env']!=env or info['exe_sha256']!=digest(exe)
                        or (old/'rc').read_text().strip()!='0'):
                    raise ValueError(f'Incompatible host record {old}')
                shutil.copytree(old,wd,dirs_exist_ok=True)
                (wd/'reused.txt').write_text('Local host reference, excluded from timing comparison\n')
                continue
            if args.tower_backend and mode!='pin' and active(meta):
                env.update(OFK_TWR_NMIN='1',OFK_TWR_PROFILE='1',KOKKOS_NUM_THREADS='1')
            cmd = [str(exe),meta['file']]
            info = dict(cmd=cmd,env=env,exe_sha256=digest(exe),cpu=args.cpu,
                        platform=platform.platform(),gpu=args.gpu if mode!='pin' and args.gpu else 'none',
                        tower_backend=args.tower_backend if 'OFK_TWR_NMIN' in env else None,
                        inputs=digest(wd.parent/'sha256.txt'))
            (wd/'cmd.txt').write_text(json.dumps(info,indent=2)+'\n')
            t = time.perf_counter()
            result = subprocess.run(cmd,cwd=wd,env={**{k:v for k,v in os.environ.items() if not k.startswith('OFK_')},**env},stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT)
            elapsed = time.perf_counter()-t
            (wd/'rc').write_text(str(result.returncode)+'\n')
            (wd/'stdout.log').write_bytes(result.stdout)
            log = result.stdout.decode(errors='replace')
            if result.returncode or 'terminated normally' not in log:
                raise RuntimeError((case,mode,log[-750:]))
            if info['tower_backend']:
                counters(log,mode,info['tower_backend'])
            timing = re.search(r'Simulation CPU Time:\s+([\d.]+) seconds',log)
            (wd/'time.json').write_text(json.dumps(dict(wall_s=elapsed,
                loop_cpu_s=float(timing[1]) if timing else None))+'\n')
        print(case,flush=True)
    for mode in configs:
        verify(args.runs/mode)


if __name__ == '__main__':
    main()
