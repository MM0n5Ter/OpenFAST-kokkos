"""Build and time the R8 polar loop using the archived Helix trace."""
import csv
import os
from pathlib import Path
from statistics import median
import subprocess as sp
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_frame import CPP, HERE, ND, ROOT, build_parts


def main(primary, out):
    build = primary.parent / 'openfast-pin-omp'
    pin, fc, _, _ = build_parts(build)
    cache = (build / 'CMakeCache.txt').read_text().splitlines()
    for flag in ('DOUBLE_PRECISION', 'OPENMP'):
        if flag + ':BOOL=ON' not in cache:
            raise ValueError(flag)
    out.mkdir(parents=True)
    os.environ['OMP_NUM_THREADS'] = '1'

    def command(*args, **kwargs):
        sp.run(args, cwd=out, check=True, **kwargs)

    command(sys.executable, '-B', HERE/'extract_frame.py', pin/ND, 'reference.f90')
    source = (out/'reference.f90').read_text()
    # Remove the diagnostic return from the replay wrapper for equal ABIs.
    source = source.replace(',trig(3)', '').replace(',trig)', ')')
    source = source.replace('  trig=[psi_hub,R_ph(2,2),R_ph(2,3)]', '')
    if 'trig' in source:
        raise ValueError('unexpected replay instrumentation')
    (out/'polar.f90').write_text(source)
    flags = ['-O3', '-fopenmp', '-ffp-contract=off']
    command(fc, *flags, '-c', 'polar.f90', '-o', 'pin.o')
    command('g++', '-std=c++20', *flags, '-fno-math-errno', '-fno-trapping-math',
            '-c', CPP, '-o', 'port.o')
    command('g++', '-std=c++20', *flags, HERE/'time_polar.cpp', 'pin.o', 'port.o',
            '-lgfortran', '-o', 'polar.exe')
    trace = ROOT/'build-nodal-frame/active-omp/pin_trace/helix/trace.bin'
    raw = out/'polar-timing.csv'
    with raw.open('xb') as f:
        command(out/'polar.exe', trace, stdout=f)
    with raw.open(newline='') as f:
        rows = list(csv.DictReader(f))
    with (out/'polar-medians.csv').open('x', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(['blades','pairs','pin_ns','port_ns','port_over_pin','min_ratio','max_ratio'])
        for n in range(1, 8):
            group = [r for r in rows if int(r['blades']) == n]
            if len(group) != 20:
                raise ValueError(n)
            pin_ns, port_ns, ratio = ([float(r[key]) for r in group]
                                      for key in ('pin_ns','port_ns','port_over_pin'))
            stats = median(pin_ns), median(port_ns), median(ratio), min(ratio), max(ratio)
            writer.writerow([n, len(group), *(f'{v:.6f}' for v in stats)])


if __name__ == '__main__':
    main(*(Path(s).resolve() for s in sys.argv[1:]))
