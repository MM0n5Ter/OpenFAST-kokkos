"""Audit saved GNU runs offline, using the original VTK checkpoint as the API reference."""
import csv
from hashlib import sha256
from pathlib import Path
import subprocess as sp
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_cant import check_api, ROOT


def off(path):
    source = sp.check_output(["cpp", "-traditional-cpp", "-P", path], text=True)
    return [line.strip() for line in source.splitlines() if line.strip() and not line.lstrip().startswith("!")]


def audit(primary, work, output):
    prior = primary/"build-vtk-port"
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    reference = off(primary/"deps/openfast"/src)
    start = "subroutine setCantAngle( BladeKInputFileData )"
    if actual != off(prior/"AeroDyn_IO.f90") or actual[actual.index(start):] != reference[reference.index(start):]:
        raise ValueError("OFF code differs")
    rows, captures = [], []
    for cfg in ("r4", "r8", "omp"):
        size = 4 if cfg == "r4" else 8
        pin = (work/f"pin-{cfg}/angles.bin").read_bytes()
        if len(pin) != 25531*size:
            raise ValueError(cfg)
        for mode in ("on", "off"):
            dest = work/f"pure-{mode}-{cfg}"
            check_api(prior/(cfg+"-on"), dest)
            if (dest/"angles.bin").read_bytes() != pin or "PASS pairs=403" not in (dest/"run.log").read_text():
                raise ValueError(dest)
            rows.append([cfg, mode, 403, len(pin)//size, sha256(pin).hexdigest()])
        dest = work/f"replay-{cfg}"
        data = (dest/"trace/cant.bin").read_bytes()
        if len(data) != 12+153*6*size or (work/f"resume-{cfg}.log").read_text().strip().splitlines()[-1:] != ["pass"]:
            raise ValueError(dest)
        bodies = []
        for label in ("pin", "trace", "on"):
            lines = (dest/label/"ad_driver.out").read_bytes().splitlines()
            body = lines[next(i for i, line in enumerate(lines) if line.split()[:1] == [b"Time"]):]
            if [float(line.split()[0]) for line in body[2:]] != [0.0, 0.1]:
                raise ValueError(label)
            bodies.append(b"\n".join(body))
        if len(set(bodies)) != 1:
            raise ValueError("changed driver output")
        captures.append([cfg, 3, 153, len(data), sha256(data).hexdigest(), sha256(bodies[0]).hexdigest()])
    if (work/"pure-coverage-r8/angles.bin").read_bytes() != (work/"pin-r8/angles.bin").read_bytes():
        raise ValueError("coverage mismatch")
    if "FAIL group" not in (work/"pure-control-r8/run.log").read_text():
        raise ValueError("missed control")
    for name, columns, records in (
        ("results", "config mode pairs angles sha256", rows),
        ("replay", "config calls angles bytes capture_sha256 driver_body_sha256", captures),
    ):
        with (output/(name+".csv")).open("x", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(columns.split())
            writer.writerows(records)


if __name__ == "__main__":
    audit(*(Path(arg).resolve() for arg in sys.argv[1:]))
