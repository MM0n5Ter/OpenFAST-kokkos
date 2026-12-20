"""Compare BEMTUncoupled OFF against the pin and ON against a pre-fix snapshot."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess

SOURCE = Path("modules/aerodyn/src/BEMTUncoupled.f90")
OVERLAY = Path(__file__).resolve().parents[2] / "src" / SOURCE


def check_io_lines(folder):
    """Audit all remaining differences in GNU x86-64 disassembly."""
    roots = [folder/"reference", folder/"candidate"]
    old, new = [(p/"unit.asm").read_text().splitlines() for p in roots]
    sources = [(p/SOURCE.name).read_text().splitlines() for p in roots]
    if len(old) != len(new):
        raise ValueError(f"{folder}: instruction count differs")
    changes = []
    for left, right in zip(old, new):
        if left == right:
            continue
        # GNU stores source locations in the Fortran runtime's I/O descriptor.
        numbers = []
        for line, source in zip((left, right), sources):
            match = re.search(r"movl\s+\$(0x[0-9a-f]+),", line)
            if not match or not 1 <= (n := int(match[1], 16)) <= len(source):
                raise ValueError(f"{folder}: unexpected instruction {line}")
            numbers.append(n)
        a, b = numbers
        statement = sources[0][a-1].strip()
        if statement != sources[1][b-1].strip() or not re.match(r"(open|write|close)\s*\(", statement, re.I):
            raise ValueError(f"{folder}: different I/O statements at {a}, {b}")
        before, after = (n.to_bytes(4, "little").hex(" ") for n in numbers)
        if left.replace(before, after, 1).replace("$"+hex(a)+",", "$"+hex(b)+",", 1) != right:
            raise ValueError(f"{folder}: difference beyond I/O line number at {a}, {b}")
        changes.append((a, b))
    return changes


def compile_module(src, work, fc, flags):
    work.mkdir(parents=True)
    shutil.copyfile(src, work / SOURCE.name)

    def output(*args):
        return subprocess.check_output(args, cwd=work, text=True)

    lines = output(fc, *flags, "-E", "-P", SOURCE.name).splitlines()
    code = [line.rstrip() for line in lines if line.strip() and not line.lstrip().startswith("!")]
    subprocess.run([fc, *flags, "-c", SOURCE.name, "-o", "unit.o"], cwd=work, check=True)
    symbols = output("nm", "-g", "--defined-only", "unit.o")
    assembly = output("objdump", "-drw", "unit.o")
    (work / "unit.asm").write_text(assembly)
    # GNU embeds source line numbers in unrelated formatted I/O. Compare the
    # changed routines directly, while checking the full module source and ABI.
    routines = ["inductionfactors2", "ac_val"]
    if "-DOPENFAST_KOKKOS" in flags:
        routines.append("ac_from_cos")
    blocks = re.split(r"(?m)(?=^[0-9a-f]+ <[^>]+>:$)", assembly)
    selected = []
    for name in routines:
        label = f"<__bemtuncoupled_MOD_{name}>:"
        matches = [b for b in blocks if b.splitlines() and b.splitlines()[0].endswith(label)]
        if len(matches) != 1 or len(matches[0].splitlines()) < 2:
            raise ValueError(f"missing or ambiguous {name} in {work}")
        selected.append(matches[0])
    return code, symbols, selected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path, help="BEMTUncoupled.f90 before the OFF correction")
    parser.add_argument("output", type=Path)
    parser.add_argument("builds", type=Path, nargs="+", help="original GNU Release build directories")
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    for build in args.builds:
        build = build.resolve()
        config = dict(re.findall(r"(?m)^(\w+):[^=\n]+=(.*)$", (build/"CMakeCache.txt").read_text()))
        if (config["CMAKE_BUILD_TYPE"] != "Release" or config.get("CMAKE_PROJECT_INCLUDE")
                or config.get("OPENFAST_KOKKOS") == "ON"):
            parser.error(f"expected a pin build at {build}")
        pin = Path(config["CMAKE_HOME_DIRECTORY"]) / SOURCE
        fc = config["CMAKE_Fortran_COMPILER"]
        flags = ["-O3", "-cpp", "-ffree-line-length-none", "-fstack-reuse=none",
                 "-DHAS_FORTRAN2008_FEATURES", "-I", build/"ftnmods"]
        if config["DOUBLE_PRECISION"] == "ON":
            flags.extend(["-DOPENFAST_DOUBLE_PRECISION", "-fdefault-real-8", "-fdefault-double-8"])
        if config["OPENMP"] == "ON":
            flags.append("-fopenmp")
        for mode, reference in (("off", pin), ("on", args.before)):
            folder = args.output / build.name / mode
            opts = flags + (["-DOPENFAST_KOKKOS"] if mode == "on" else [])
            expected = compile_module(reference, folder/"reference", fc, opts)
            actual = compile_module(OVERLAY, folder/"candidate", fc, opts)
            if ("_MOD_ac_from_cos" in actual[1]) != (mode == "on"):
                raise ValueError(f"unexpected threshold symbol in {folder}")
            for what, a, b in zip(("source", "symbols", "disassembly with relocations"), expected, actual):
                if a != b:
                    raise ValueError(f"{folder}: {what} differs")
            print(build.name, mode, "PASS, I/O line shifts", check_io_lines(folder), flush=True)


if __name__ == "__main__":
    main()
