"""Check serial L0 dumps in fresh processes with different OpenMP settings."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile


def check(exe, seed, folder):
    hashes = []
    for index, threads in enumerate(("1", "1", "4", "4")):
        path = folder / f"{exe.stem}-{seed}-{index}.bin"
        subprocess.run([exe.resolve(), str(seed), path], check=True,
                       env=dict(os.environ, OMP_NUM_THREADS=threads, OPENBLAS_NUM_THREADS="1"),
                       stdout=subprocess.DEVNULL)
        data = path.read_bytes()
        if not data:
            raise ValueError(f"empty dump: {path}")
        hashes.append(hashlib.md5(data, usedforsecurity=False).hexdigest())
    if len(set(hashes)) != 1:
        raise ValueError(f"{exe} seed {seed}: {hashes}")
    print(exe, seed, len(data), hashes[0])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executables", nargs="+", type=Path)
    for executable in parser.parse_args().executables:
        with tempfile.TemporaryDirectory() as tmp:
            for value in (1, 7):
                check(executable, value, Path(tmp))
