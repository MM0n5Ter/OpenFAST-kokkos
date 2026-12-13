"""Time paired stock AeroDyn decks from a staged CTest directory."""
import argparse
import csv
from pathlib import Path
import os
import shutil
import statistics
import subprocess
import time
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare_driver_outputs import STOCK_CASE_OUTPUTS, read_payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=STOCK_CASE_OUTPUTS, action="append")
    parser.add_argument("--pairs", type=int, default=5)
    for arg in ("staged", "pin", "overlay", "dest"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    if args.pairs < 1:
        parser.error("at least one measured pair is required")
    cases = args.case or list(STOCK_CASE_OUTPUTS)
    args.dest.mkdir(parents=True)
    env = dict(os.environ, OMP_NUM_THREADS="4", OPENBLAS_NUM_THREADS="1",
               OMP_DYNAMIC="FALSE", OMP_PROC_BIND="FALSE")
    for name in ("5MW_Baseline", "AWT27"):
        relative = Path("glue-codes/openfast") / name
        shutil.copytree(args.staged.parents[1] / relative, args.dest / relative)
    failed = False
    for variant in ("pin", "overlay"):
        for case in ["BAR_Baseline", *cases]:
            shutil.copytree(args.staged / case, args.dest / variant / "aerodyn" / case,
                            ignore=shutil.ignore_patterns("*.outb", "*.log", "*.html"))
    with (args.dest / "timing.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["case", "pair", "variant", "seconds"])
        for case in cases:
            outputs = STOCK_CASE_OUTPUTS[case]
            ratios = []
            for pair in range(args.pairs + 1):
                times = {}
                for variant in (("overlay", "pin") if pair % 2 else ("pin", "overlay")):
                    folder = args.dest / variant / "aerodyn" / case
                    exe = getattr(args, variant).resolve()
                    for output in outputs:
                        (folder / output).unlink(missing_ok=True)
                    with (folder / f"run-{pair}.log").open("wb") as log:
                        start = time.perf_counter()
                        subprocess.run([exe, "ad_driver.dvr"], cwd=folder, env=env,
                                       stdout=log, stderr=subprocess.STDOUT, check=True)
                        times[variant] = time.perf_counter() - start
                    writer.writerow([case, pair, variant, times[variant]])
                    stream.flush()
                for output in outputs:
                    path = Path("aerodyn") / case / output
                    if read_payload(args.dest / "pin" / path) != read_payload(args.dest / "overlay" / path):
                        raise ValueError(f"{path} pair {pair} differs")
                if pair:
                    ratios.append(times["overlay"] / times["pin"])
            ratio = statistics.median(ratios)
            failed |= ratio > 1.10
            print(case, f"{ratio:.4f}", "PASS" if ratio <= 1.10 else "FAIL", flush=True)
    sys.exit(int(failed))


if __name__ == "__main__":
    main()
