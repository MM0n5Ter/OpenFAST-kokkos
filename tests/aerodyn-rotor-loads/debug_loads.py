"""Check a debug-symbol build of the final Job 4 output module against the pin."""
import hashlib
from pathlib import Path
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(HERE.parent/'aerodyn-calc-write-all-bld-nd-output')]
from fixture import generate
from run_l0 import build_parts


def main(pin_build,clean,out):
    pin,fc,flags,libs = build_parts(pin_build)
    out.mkdir(parents=True)
    io = Path('modules/aerodyn/src/AeroDyn_IO.f90')
    text = (pin/io).read_text()
    if text.count('MODULE AeroDyn_IO\n') != 2:
        raise ValueError('Unexpected module declaration')
    (out/'ref.f90').write_text(text.replace('MODULE AeroDyn_IO\n','MODULE AeroDyn_IO_ref\n'))
    generate(out/'caller.f90')
    def run(*cmd):
        sp.run(cmd,cwd=out,check=True)
    common = [fc,'-I',out,*flags,'-O0','-g','-ffrontend-optimize']
    run(*common,'-c','ref.f90','-o','ref.o')
    run(*common,'-DOPENFAST_KOKKOS','-c',ROOT/'src'/io,'-o','port.o')
    kernel = ROOT/'src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp'
    run('g++','-std=c++20','-O0','-g','-ffp-contract=off','-fno-math-errno',
        '-fno-trapping-math','-c',kernel,'-o','loads.o')
    run(fc,'-I',out,*flags,'-g','-O0','-fcheck=all','-Wl,--stack,33554432',
        'caller.f90','port.o','ref.o','loads.o',clean/'libofk_kernels.a',*libs,
        '-lstdc++','-o','caller.exe')
    run(out/'caller.exe')
    data = (out/'loads.bin').read_bytes()
    if len(data)!=408*13*8 or data!=(ROOT/'build-rotor-loads/pin-r8/loads.bin').read_bytes():
        raise ValueError('Release reference mismatch')
    print('Matched Release stream',len(data),hashlib.sha256(data).hexdigest())


if __name__=='__main__':
    main(*(Path(x).resolve() for x in sys.argv[1:]))
