"""Build disposable scalar mutants against an existing serial pin (GNU/Ninja)."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
MUTANTS = {
    "bemt_projection.cpp": [
        ("axial_drag ?", "!axial_drag ?"),
        ("tangential_drag ?", "!tangential_drag ?"),
        ("std::max(Real{-1}, factor)", "std::max(Real{1}, factor)"),
        ("tip_enabled ?", "!tip_enabled ?"),
        ("hub_enabled ?", "!hub_enabled ?"),
        ("if (!momentum)", "if (momentum)"),
        ("momentum && axial_limit", "momentum || axial_limit"),
        ("if (axial_limit)", "if (!axial_limit)"),
        ("if (tangential_limit)", "if (!tangential_limit)"),
        ("k <= Real{2}", "k <= Real{1}"),
        ("< static_cast<Real>(1e-6)", "< static_cast<Real>(0)"),
        ("if (rotation)", "if (!rotation)"),
        ("if (equal_reals(cosine, 0.0))", "if (!equal_reals(cosine, 0.0))"),
        ("if (vx < Real{0})", "if (vx > Real{0})"),
        ("if (skew)", "if (!skew)"),
        ("if (singular)", "if (!singular)"),
        ("if (!skew)", "if (skew)"),
        ("if (!forward)", "if (forward)"),
        ("if (a != c)", "if (a == c)"),
        ("std::abs(fa) > std::abs(fb)", "std::abs(fa) < std::abs(fb)"),
        ("numerator <= Real{0}", "numerator > Real{0}"),
        ("Real{3} * m * denominator", "Real{1} * m * denominator"),
        ("Real{0.5} * old_previous", "Real{1} * old_previous"),
        ("m > 0 ? b + tol", "m < 0 ? b + tol"),
    ],
    "dbemt_step.cpp": [
        ("tau1 > cap", "tau1 < cap"),
        ("span * span", "span"),
        ("Real{1} - k_oye", "Real{1} + k_oye"),
        ("2.0 * k2[component]", "3.0 * k2[component]"),
        ("dt / 24.0", "dt / 23.0"),
    ],
    "dbemt_discrete.hpp": [
        ("future[component] - current", "future[component] + current"),
        ("Real{1} - k_tau", "Real{1} + k_tau"),
        ("coupling * decay1", "coupling * decay2"),
    ],
}


def build(folder):
    subprocess.run(["cmake", "--build", folder, "--parallel", "3"], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin_build", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    root = args.dest.resolve()
    root.mkdir(parents=True)
    for name in ("src", "tests/bemt", "tests/dbemt", "examples/fortran-kokkos"):
        shutil.copytree(ROOT / name, root / name)
    failures = []
    for unit in ("bemt", "dbemt"):
        folder = root / f"build-{unit}"
        subprocess.run(["cmake", "-S", root / "tests" / unit, "-B", folder, "-G", "Ninja",
                        f"-DOPENFAST_SOURCE={ROOT / 'deps/openfast'}",
                        f"-DOPENFAST_PIN_BUILD={args.pin_build.resolve()}",
                        f"-DPython3_EXECUTABLE={sys.executable}", "-DCMAKE_BUILD_TYPE=Release"],
                       check=True)
        build(folder)
        test = ["ctest", "--test-dir", folder, "--output-on-failure"]
        subprocess.run(test, check=True)
        for name, changes in MUTANTS.items():
            path = root / "src/modules/kokkos/src" / unit / name
            if not path.exists():
                continue
            original = path.read_text()
            for old, new in changes:
                if old not in original:
                    raise ValueError(old)
                try:
                    path.write_text(original.replace(old, new))
                    build(folder)
                    run = subprocess.run(test, capture_output=True, text=True)
                    caught = run.returncode and any(word in run.stdout.lower()
                                                     for word in ("mismatch", "differs", "error stop"))
                    print("DETECTED" if caught else "REVIEW", name, old, flush=True)
                    if not caught:
                        failures.append(old)
                finally:
                    path.write_text(original)
    if failures:
        sys.exit(f"Review these mutants: {failures}")


if __name__ == "__main__":
    main()
