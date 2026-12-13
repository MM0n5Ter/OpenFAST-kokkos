"""Compare GNU objdump PE export tables from paired Windows build trees."""
import argparse
from pathlib import Path
import re
import subprocess


def exports(path):
    data = subprocess.check_output(["objdump", "-p", path], text=True, errors="replace")
    table = re.search(r"Export Address Table\s+([0-9a-fA-F]+)\s+\[Name Pointer/Ordinal\] Table\s+([0-9a-fA-F]+)", data)
    names = data.partition("[Ordinal/Name Pointer] Table")[2]
    entries = re.findall(r"(?m)^\s*\[\s*\d+\]\s+\+base\[\s*(\d+)\]\s+\w+\s+(\S+)", names)
    if not table or not entries or any(int(size, 16) != len(entries) for size in table.groups()):
        raise ValueError(f"Empty, unnamed or unsupported exports: {path}")
    return sorted(entries)


def libraries(root):
    return {p.relative_to(root) for tree in ("modules", "glue-codes")
            for p in (root / tree).rglob("*.dll")}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin", type=Path)
    parser.add_argument("overlay", type=Path)
    args = parser.parse_args()
    paths = libraries(args.pin)
    if not paths or paths != libraries(args.overlay):
        raise ValueError(f"Missing DLLs or different paths: {paths ^ libraries(args.overlay)}")
    for path in sorted(paths):
        original = exports(args.pin / path)
        candidate = exports(args.overlay / path)
        if original != candidate:
            raise ValueError(f"{path}: {set(original) ^ set(candidate)}")
        print(path, len(original), "PASS")
