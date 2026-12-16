#!/usr/bin/env python3
"""Pack run.py results for publication, or restore them in a fresh workspace."""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import shlex
import shutil
import tarfile


def relative(name):
    path = Path(name)
    if path.is_absolute() or not path.parts or ".." in path.parts:
        raise ValueError(f"Unsafe archive path: {name!r}")
    return path


def verified_runs(work):
    """Check both copies of every input against the original run manifest."""
    jobs = {}
    for record in sorted((work / "runs").glob("*/*/run.json")):
        case = record.parent
        label = case.parent
        meta = json.loads(record.read_text())
        expected = "profile" if meta["profile"] else meta["case"]
        if (case.name != expected or label.name != meta["label"] or
                (case / "rc").read_text().strip() != "0"):
            raise ValueError(f"Invalid job: {record}")
        lines = (case / "input.sha256").read_text().splitlines()
        if not lines:
            raise ValueError(f"Empty manifest: {case}")
        for line in lines:
            digest, name = line.split("  ", 1)
            src = relative(name)
            # The profile run reuses bar-180 and its shared BAR_Baseline.
            dst = Path(case.name, *src.parts[1:]) if src.parts[0] == meta["case"] else src
            for path in (work / "input" / src, label / dst):
                if sha256(path.read_bytes()).hexdigest() != digest:
                    raise ValueError(f"Input checksum mismatch: {path}")
        jobs.setdefault(label, []).append(case)
    if not jobs:
        raise ValueError("No completed jobs found")
    return jobs


def published_bytes(path):
    data = path.read_bytes()
    if path.name == "run.json":
        meta = json.loads(data)
        if meta["hardware"] == "serial":
            meta["node"] = "local"
            data = (json.dumps(meta, indent=2) + "\n").encode()
    elif path.name == "cmd.txt":
        args = shlex.split(data.decode())
        i, = [i for i, arg in enumerate(args) if arg.startswith(("/", "$BUILDS/")) and "/build-" in arg]
        binary = '"$BUILDS"/build-' + shlex.quote(args[i].rsplit("/build-", 1)[1])
        data = f"{shlex.join(args[:i])} {binary} {shlex.join(args[i+1:])}\n".encode()
    elif path.name == "stdout.log":
        case = path.parent
        folder = f"$WORK/runs/{case.parent.name}/{case.name}".encode()
        data = re.sub(rb"(?m)^([ \t]*- Directory:[ \t]*)[^\r\n]*",
                      lambda m: m[1] + folder, data)
    return data


def archive(root, dirs, output, records_only=False):
    output.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(output, "w:xz", preset=3) as tar:
        for folder in sorted(dirs):
            for path in sorted(folder.rglob("*")):
                name = path.relative_to(root)
                if (not path.is_file() or path.suffix == ".pyc" or
                        any(p.startswith(".") or p == "__pycache__" for p in name.parts)):
                    continue
                if records_only and path.name not in {
                        "CMD", "cmd.txt", "input.sha256", "run.json", "rc", "stdout.log", "time.txt"}:
                    continue
                data = published_bytes(path)
                # Fresh TarInfo avoids storing the local owner, timestamps and permissions.
                info = tarfile.TarInfo(name.as_posix())
                info.size = len(data)
                tar.addfile(info, BytesIO(data))


def pack(work, dest):
    jobs = verified_runs(work)
    archive(work / "input", [work / "input"], dest / "input/decks.tar.xz")
    for label, cases in jobs.items():
        archive(label, cases + [label / "BAR_Baseline"],
                dest / "runs" / label.name / "evidence.tar.xz")


def records(work, dest):
    """Retain command lines, job metadata and solver logs for remote runs."""
    for label, cases in verified_runs(work).items():
        archive(label, cases, dest / "runs" / label.name / "records.tar.xz", records_only=True)


def restore(archive_path, root):
    # Accept only ordinary files. Never create links or apply archive permissions.
    with tarfile.open(archive_path, "r:xz") as tar:
        for member in tar:
            if not member.isfile():
                raise ValueError(f"Unexpected archive member: {member.name}")
            path = root / relative(member.name)
            path.parent.mkdir(parents=True, exist_ok=True)
            with tar.extractfile(member) as src, path.open("xb") as dst:
                shutil.copyfileobj(src, dst)


def unpack(dest, work):
    work.mkdir(parents=True, exist_ok=True)
    if any(work.iterdir()):
        raise ValueError(f"Restore into a fresh directory: {work}")
    restore(dest / "input/decks.tar.xz", work / "input")
    for evidence in sorted((dest / "runs").glob("*/evidence.tar.xz")):
        restore(evidence, work / "runs" / evidence.parent.name)
    verified_runs(work)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("pack", "records", "unpack"))
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    actions = {"pack": pack, "records": records, "unpack": unpack}
    actions[args.action](args.source, args.destination)
