"""Check GNU module definitions and Windows exports without rerunning L0."""
import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess


def definitions(path):
    text = subprocess.check_output(["nm", "-g", "--defined-only", path], text=True)
    names = sorted(re.findall(r"\b([A-Z]) (\w+_MOD_\w+)$", text, re.M))
    if not names:
        raise ValueError(f"no module symbols in {path}")
    return names


def symbols(path):
    prefix = "__aerodyn_io_ref_MOD_" if path.name == "oracle.o" else "__aerodyn_io_MOD_"
    names = [(kind, name[len(prefix):]) for kind, name in definitions(path) if name.startswith(prefix)]
    if names.count(("T", "ad_setvtkdefaultbladeparams")) != 1:
        raise ValueError(f"missing or ambiguous public procedure in {path}")
    return names


def exports(path):
    text = subprocess.check_output(["objdump", "-p", path], text=True)
    return parse_exports(text, path)


def parse_exports(text, path):
    """Read the actual PE ordinal and name in both GNU objdump layouts."""
    base = re.search(r"^Ordinal Base\s+(\d+)\s*$", text, re.M)
    _, marker, tail = text.partition("[Ordinal/Name Pointer] Table")
    if not marker or not base:
        raise ValueError(f"missing PE export table in {path}")
    offset = int(base[1])
    lines = tail.strip().split("\n\n", 1)[0].splitlines()
    extended = lines and lines[0].startswith("-- Ordinal Base")
    if extended:
        if (lines[0].split() != ["--", "Ordinal", "Base", str(offset)] or
                len(lines) < 2 or lines[1].split() != ["Ordinal", "Hint", "Name"]):
            raise ValueError(f"unexpected PE export header in {path}")
        lines = lines[2:]
    entries = []
    for line in lines:
        row = re.fullmatch(r"\s*\[\s*(\d+)\]\s+(?:\+base\[\s*(\d+)\]\s+[0-9a-fA-F]+\s+)?(\S+)\s*", line)
        if not row or (row[2] is not None) != extended:
            raise ValueError(f"unrecognized PE export in {path}: {line}")
        ordinal = offset + int(row[1])
        if extended and ordinal != int(row[2]):
            raise ValueError(f"inconsistent PE ordinal in {path}: {line}")
        entries.append((ordinal, row[3]))
    if not entries:
        raise ValueError(f"unrecognized PE export table in {path}")
    return entries


def compare(read, before, after):
    a, b = read(before), read(after)
    if a != b:
        missing, extra = Counter(a) - Counter(b), Counter(b) - Counter(a)
        raise ValueError(f"{before} vs {after}: missing {missing.most_common(5)}, "
                         f"extra {extra.most_common(5)}, order differs if both empty")
    print(f"{after}: {len(a)} matching {read.__name__}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", type=Path, help="saved run_l0 directories, r4-on through omp-off")
    parser.add_argument("pin", type=Path, help="original Release R8 build")
    parser.add_argument("overlay", type=Path, help="integrated Release R8 build")
    parser.add_argument("dll_root", type=Path, help="relinked modules directory's parent")
    parser.add_argument("--off", type=Path, help="OFF Release R8 build")
    parser.add_argument("--prior-off", type=Path, help="pre-VTK OFF build for attribution")
    args = parser.parse_args()
    if args.prior_off and not args.off:
        parser.error("--prior-off requires --off")
    for config in ("r4", "r8", "omp"):
        for mode in ("on", "off"):
            folder = args.port / f"{config}-{mode}"
            compare(symbols, folder / "oracle.o", folder / "candidate.o")
    archive = Path("modules/aerodyn/libaerodynlib.a")
    compare(symbols, args.pin / archive, args.overlay / archive)
    for dll in ("modules/aerodyn/libaerodyn_inflow_c_binding.dll",
                "modules/openfast-library/libopenfastlib.dll"):
        compare(exports, args.pin / dll, args.dll_root / dll)
    if args.off:
        compare(symbols, args.pin / archive, args.off / archive)
        if args.prior_off:
            compare(definitions, args.prior_off / archive, args.off / archive)
        compare(definitions, args.pin / archive, args.off / archive)


if __name__ == "__main__":
    main()
