"""Compare the ordinary lookup ABI before and after sharing the nodal resolver (Linux)."""
import argparse
import ctypes as ct
from pathlib import Path
import re
import subprocess
import tempfile


def compile_lookup(source, library):
    subprocess.run(["g++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", "-fPIC",
                    "-shared", source.resolve(), "-o", library], check=True)
    lookup = ct.CDLL(str(library)).ofk_set_out_param_lookup
    lookup.restype = None
    lookup.argtypes = [ct.c_int, ct.c_int, ct.c_char_p] * 2 + [ct.POINTER(ct.c_int)] * 4
    return lookup


def check(before, params, work):
    candidate = Path(__file__).resolve().parents[2]/"src/modules/kokkos/src/aerodyn-setoutparam/setoutparam.cpp"
    functions = [compile_lookup(src, work/f"{label}.so") for label, src in
                 (("before", before), ("after", candidate))]
    block = params.read_text().split("ValidParamAry(1606)", 1)[1].split("ParamIndxAry(1606)", 1)[0]
    names = [name.rstrip() for name in re.findall(r'"([^"]+)"', block)]
    n = len(names)
    if n != 1606 or names != sorted(set(names)):
        raise ValueError("unexpected ordinary table")
    requests = [prefix + name.lower() for name in names for prefix in ("", "-", "_", "m", "M")]
    requests += ["", "-", "m", "BAD", "-BAD", " "+names[0], names[-1].ljust(19)+"x"]
    count = len(requests)
    table = "".join(name.ljust(19) for name in names).encode("ascii")
    inputs = "".join(req.ljust(20) for req in requests).encode("ascii")
    # Synthetic zero-origin IDs and masks isolate the C ABI from Fortran setup.
    ids = (ct.c_int * n)(*reversed(range(n)))
    for mask in ([0]*n, [1]*n, [i % 3 == 0 for i in range(n)]):
        results = []
        for lookup in functions:
            rows, signs = (ct.c_int * count)(), (ct.c_int * count)()
            lookup(count, 20, inputs, n, 19, table, ids, (ct.c_int * n)(*mask), rows, signs)
            results.append((bytes(rows), bytes(signs)))
        if results[0] != results[1]:
            raise ValueError("ordinary lookup changed")
    print(f"PASS ordinary {n} names, {count} requests x 3 masks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("params", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        check(args.before, args.params, Path(temp))
