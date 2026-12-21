"""Store or restore an elliptical-wing CPU evaluation with one archive per build."""

import argparse
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import tarfile

from prepare import CASES
from run import LABELS, MODES, sha

INPUT = Path("input/decks.tar.xz")
RECORDS = (Path("runs/metadata.json"), Path("runs/timings.csv"))
EVIDENCE = {mode: Path("runs", label, "evidence.tar.xz") for mode, label in LABELS.items()}


def verify(raw):
    """Check the original deck and the copies used by every process, including warmups."""
    jobs = []
    decks = sorted(raw.glob("*/*/input"))
    for deck in decks:
        manifest = {f.name: sha(f) for f in deck.iterdir() if not f.name.startswith(".")}
        if "CMD" not in manifest:
            raise ValueError(f"Missing deck command in {deck}")
        groups = sorted(deck.parent.glob("*/runs")) or [deck.parent / "runs"]
        for group in groups:
            if {p.name for p in group.iterdir() if p.is_dir()} != set(MODES):
                raise ValueError(f"Incomplete triplet in {group}")
            for mode in MODES:
                run = group / mode
                lines = (run / "input.sha256").read_text().splitlines()
                expected = [f"{manifest[name]}  {name}" for name in sorted(manifest)]
                if lines != expected or any(sha(run / name) != h for name, h in manifest.items()):
                    raise ValueError(f"Input mismatch in {run}")
                log = (run / "stdout.log").read_text(errors="replace")
                if (run / "rc").read_text().strip() != "0" or "terminated normally" not in log.lower():
                    raise ValueError(f"Failed run in {run}")
                command = json.loads((run / "cmd.txt").read_text())
                if (
                    command["environment"].get("OFK_MODE", "pin") != mode
                    or not float((run / "time.txt").read_text()) > 0
                ):
                    raise ValueError(f"Invalid command or timing in {run}")
                jobs.append(run)
    if not jobs or {r.parent for r in raw.rglob("rc")} != set(jobs):
        raise ValueError("No runs or unmatched run records")
    return decks, jobs


def published_bytes(path, raw):
    data = path.read_bytes()
    if path.name == "cmd.txt":
        cmd = json.loads(data)
        mode = path.parent.name
        case = path.relative_to(raw).parts[0]
        root = "$PIN" if mode == "pin" else "$PORT"
        if not cmd["argv"][0].endswith("/" + CASES[case][1]):
            raise ValueError(f"Unexpected executable in {path}")
        cmd["argv"][0] = f"{root}/{CASES[case][1]}"
        data = json.dumps(cmd, indent=2).encode()
    elif path.name == "stdout.log":
        folder = b"$WORK/" + path.parent.relative_to(raw).as_posix().encode()
        data = re.sub(rb"(?m)^([ \t]*- Directory:[ \t]*)[^\r\n]*", lambda m: m[1] + folder, data)
    return data


def archive(raw, folders, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(dest, "x:xz", preset=3) as tar:
        for folder in sorted(folders):
            for path in sorted(folder.rglob("*")):
                name = path.relative_to(raw)
                if not path.is_file() or any(part.startswith(".") for part in name.parts):
                    continue
                data = published_bytes(path, raw)
                info = tarfile.TarInfo(name.as_posix())
                info.size = len(data)
                tar.addfile(info, BytesIO(data))


def checksums(home):
    files = [INPUT, *RECORDS, *EVIDENCE.values()]
    return "".join(f"{sha(home / f)}  {f.as_posix()}\n" for f in files)


def pack(raw, home):
    decks, jobs = verify(raw)
    meta = json.loads((raw / "metadata.json").read_text())
    if meta["backends"] != ["SERIAL"]:
        raise ValueError("This archive layout labels the Kokkos Serial configuration only")
    archive(raw, decks, home / INPUT)
    for mode, target in EVIDENCE.items():
        archive(raw, [p for p in jobs if p.name == mode], home / target)
    for target in RECORDS:
        shutil.copyfile(raw / target.name, home / target)
    (home / "archives.sha256").write_text(checksums(home))
    print(f"Archived {len(decks)} input decks and {len(jobs)} runs in {home}")


def unpack(home, raw):
    if checksums(home) != (home / "archives.sha256").read_text():
        raise ValueError("Archive checksum mismatch")
    raw.mkdir(parents=True, exist_ok=False)
    for src in [INPUT, *EVIDENCE.values()]:
        with tarfile.open(home / src, "r:xz") as tar:
            for member in tar:
                name = Path(member.name)
                if not member.isfile() or name.is_absolute() or ".." in name.parts:
                    raise ValueError(f"Invalid archive member {name}")
                target = raw / name
                target.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as data, target.open("xb") as output:
                    shutil.copyfileobj(data, output)
    for rec in RECORDS:
        shutil.copyfile(home / rec, raw / rec.name)
    decks, jobs = verify(raw)
    print(f"Verified {len(decks)} input decks and {len(jobs)} runs in {raw}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["pack", "unpack"])
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    (pack if args.action == "pack" else unpack)(args.source, args.destination)
