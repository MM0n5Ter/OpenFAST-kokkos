"""Independent GNU MATMUL probe and three-blade HelicalWake driver inputs."""
import argparse
import csv
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import os

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MODES = {'plain':['-O0'], 'frontend':['-O0','-ffrontend-optimize'],
         'debug':['-Og'], 'release':['-O3'], 'library':['-O3','-finline-matmul-limit=0']}


def vectors():
    with (HERE/'diagnostic.csv').open() as fp:
        row = next(csv.DictReader(fp))
    a,b,c,x,y,z = (float(row[k]) for k in ('dcm11','dcm12','dcm13','fx','fy','fz'))
    yield (a,0,0,b,1,0,c,0,1,x,y,z)
    rng = random.Random(7334)
    for _ in range(256):
        yield tuple(2*rng.random()-1 for _ in range(12))


def probe(build, out):
    out.mkdir(parents=True)
    (out/'vectors.bin').write_bytes(b''.join(struct.pack('<12d',*v) for v in vectors()))
    for name,opts in MODES.items():
        wd = out/name
        wd.mkdir()
        cmd = ['gfortran','-ffp-contract=off',*opts,'-c',HERE/'matmul_probe.f90','-o','probe.o']
        subprocess.run(cmd,cwd=wd,check=True)
        symbols = subprocess.check_output(['nm','-u','probe.o'],cwd=wd)
        (wd/'imports.txt').write_bytes(symbols)
        subprocess.run(['gfortran','probe.o',build/'libofk_kernels.a','-lstdc++','-o','probe.exe'],
                       cwd=wd,check=True)
        subprocess.run([wd/'probe.exe'],cwd=wd,check=True)


def helix(pin,build,out):
    src = ROOT/'build-nodal-frame/active-r8/input/helix'
    for mode in ['pin','strict','fast']:
        wd = out/mode
        shutil.copytree(src,wd)
        deck = wd/'Helix_AeroDyn.dat'
        data,n = re.subn(rb'(?m)^2(?= +BldNd_BladesOut\b)',b'3',deck.read_bytes())
        if n!=1:
            raise ValueError(deck)
        deck.write_bytes(data)
        driver = (pin if mode=='pin' else build)/'modules/aerodyn/aerodyn_driver.exe'
        env = dict(os.environ,OMP_NUM_THREADS='1',OPENBLAS_NUM_THREADS='1',OMP_PROC_BIND='false',
                   OFK_MODE='fast' if mode=='fast' else 'strict')
        with (wd/'driver.log').open('xb') as log:
            subprocess.run([driver,'ad_driver.dvr'],cwd=wd,env=env,stdout=log,
                           stderr=subprocess.STDOUT,check=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ['pin','build','out']:
        p.add_argument(name,type=lambda v:Path(v).resolve())
    p.add_argument('steps',nargs='+',choices=['probe','helix'])
    args=p.parse_args()
    if 'probe' in args.steps:
        probe(args.build,args.out/'probe')
    if 'helix' in args.steps:
        helix(args.pin,args.build,args.out/'helix')
