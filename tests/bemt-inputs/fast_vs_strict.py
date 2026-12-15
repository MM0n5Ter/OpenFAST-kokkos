"""Unit 5 S4 gate 3: fast vs strict at system level. For each .outb/.out file of <strict dir> (recursive) and the same
path under <fast dir>: 'identical' if the channel data are bitwise equal, else the number of differing channels, the
worst channel by max|fast - strict| / max(max|strict|, 1e-6) over time, and the r-test verdict of the pin's own
pass_fail.passing_channels (RTOL 2, ATOL 1.9 = CTEST_RTEST_RTOL/ATOL) with fast as test and strict as baseline.
  python fast_vs_strict.py <deps/openfast/reg_tests/lib> <strict dir> <fast dir>
Prints one line per file and a final 'FVS worst ...' line. Needs numpy (venv-rtest)."""
import glob, os, sys
import numpy as np
sys.path.insert(0, sys.argv[1])
from fast_io import load_output  # noqa: E402
from pass_fail import passing_channels  # noqa: E402
a_dir, b_dir = sys.argv[2], sys.argv[3]
worst = (0.0, '-', '-')
files = sorted(glob.glob(os.path.join(a_dir, '**', '*.outb'), recursive=True) +
               glob.glob(os.path.join(a_dir, '**', '*.out'), recursive=True))
nid = 0
for f in files:
    rel = os.path.relpath(f, a_dir); g = os.path.join(b_dir, rel)
    if not os.path.exists(g):
        print(f'FVS {rel}: MISSING in fast dir'); continue
    try:
        a, ia = load_output(f)[0:2]; b = load_output(g)[0]
    except Exception as e:
        print(f'FVS {rel}: UNREADABLE by fast_io ({type(e).__name__})'); continue
    if a.shape != b.shape:
        print(f'FVS {rel}: SHAPE {a.shape} vs {b.shape}'); continue
    if np.array_equal(a, b, equal_nan=True):
        nid += 1; print(f'FVS {rel}: identical ({a.shape[1]} channels)'); continue
    d = np.abs(b - a).max(axis=0) / np.maximum(np.abs(a).max(axis=0), 1e-6)
    k = int(np.nanargmax(d)); names = ia['attribute_names'] if isinstance(ia, dict) and 'attribute_names' in ia else None
    nm = names[k] if names is not None else f'#{k}'
    ok = passing_channels(b.T, a.T, 2.0, 1.9)
    print(f'FVS {rel}: {int((d > 0).sum())} of {a.shape[1]} channels differ; worst {nm} rel {d[k]:.3e}; r-test {"pass" if ok.all() else "FAIL"}')
    if d[k] > worst[0]: worst = (d[k], rel, nm)
print(f'FVS worst rel {worst[0]:.3e} ({worst[1]} {worst[2]}); {nid} of {len(files)} files identical')
