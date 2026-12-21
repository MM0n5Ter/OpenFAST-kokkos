"""Isolated Windows GNU experiment using the saved frozen oracle."""
from pathlib import Path
import os
import subprocess as sp
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'aerodyn-calc-write-all-bld-nd-output'))
from run_l0 import build_parts


def run(primary, root, cfg):
    os.environ.update(OPENBLAS_NUM_THREADS='1',OMP_NUM_THREADS='4' if cfg=='omp' else '1')
    saved = primary/'build-vtk-port'/(cfg+'-on')
    _,fc,flags,libs = build_parts(primary.parent/('openfast-pin-'+cfg))
    work = root/cfg
    work.mkdir()
    defs = [f for f in flags if f=='-DOPENFAST_DOUBLE_PRECISION']
    if bool(defs)!=(cfg!='r4'):
        raise ValueError('precision')
    sp.run(['g++','-std=c++20','-O3','-ffp-contract=off','-fno-math-errno','-fno-trapping-math',
            *defs,'-c',here/'candidate.cpp','-o','probe_cpp.o'],cwd=work,check=True)
    sp.run([fc,*flags,'-O3','-c',here/'candidate.f90'],cwd=work,check=True)
    sp.run([fc,*flags,'-O3','-I',saved,here/'probe.f90','candidate.o','probe_cpp.o',
            saved/'oracle.o',*libs,'-lstdc++','-o','probe.exe'],cwd=work,check=True)
    with (work/'measurements.txt').open('xb') as out:
        sp.run([work/'probe.exe'],cwd=work,check=True,stdout=out)


if __name__=='__main__':
    for name in sys.argv[3:]:
        run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),name)
