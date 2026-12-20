"""Run the frozen or overlay GNU nodal selector against a renamed pin and independent expected records."""
import argparse
from contextlib import redirect_stdout
from hashlib import sha256
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output")]
from audit_table import audit
from selection_cases import cases, ints, predict
from run_l0 import build_parts, build_nodal_cpp, MODULE

MUTATIONS = {
    "drop_sign": ("if (p%BldNd_OutParam(I)%SignM /= 1) then", "if (.false.) then"),
    "wrong_name": ("= p%BldNd_OutParam(I)%Name(2:)", "= p%BldNd_OutParam(I)%Name(3:)"),
    "disabled": ("InvalidOutput( BldNd_Fbxa ) = .true.", "InvalidOutput( BldNd_Fbxa ) = .false."),
    "row_as_id": ("%Indx  = ParamIndxAry(Indx)", "%Indx  = Indx"),
    "mask_shift": ("InvalidOutput( ParamIndxAry(Indx) )", "InvalidOutput( mod(ParamIndxAry(Indx),156)+1 )"),
    "stop_on_unknown": ('//" is not an available output channel.",ErrStat,ErrMsg,RoutineName)',
                        '//" is not an available output channel.",ErrStat,ErrMsg,RoutineName)\n         return'),
    "wake": ("if (p_AD%Wake_Mod /= WakeMod_BEMT) then", "if (p_AD%Wake_Mod == WakeMod_BEMT) then"),
    "ua": (".not. p_AD%UA_Flag .or. p_AD%Wake_Mod == WakeMod_FVW",
           ".not. p_AD%UA_Flag .and. p_AD%Wake_Mod == WakeMod_FVW"),
}


def fixtures(source, work, stride):
    with (work/"inventory.txt").open("x") as report, redirect_stdout(report):
        names, indices, units = audit(source)
    table = dict(zip(names, zip(indices, units)))
    records = [(tag, *predict(table, requests, stride, **options))
               for tag, requests, options in cases(table, stride)]
    (work/"cases.bin").write_bytes(ints(len(records))+b"".join(row[1] for row in records))
    return records


def verify(work, records):
    data = (work/"pairs.bin").read_bytes()
    offset = 0
    for tag, _, expected in records:
        actual = data[offset:offset+len(expected)]
        if actual != expected:
            pos = next((i for i,(a,b) in enumerate(zip(actual,expected)) if a != b), len(actual))
            r = slice(max(0,pos-15),pos+70)
            raise ValueError(f"{tag} byte {pos}: observed {actual[r]!r}, expected {expected[r]!r}")
        offset += len(expected)
    if not data or len(data) != offset:
        raise ValueError("incomplete or trailing data")
    print(work.name, len(records), "pairs", len(data), "bytes", sha256(data).hexdigest(), flush=True)


def instances(build, work, previous):
    """Link a new A/B/A caller to the saved unmodified public L0 objects."""
    _, fc, flags, libs = build_parts(build)
    work.mkdir(parents=True)
    exe = work/"instances.exe"
    stack = ["-Wl,--stack,33554432"] if os.name == "nt" else []
    extra = [previous/"nodal.o", previous/"lookup.o", "-lstdc++"] if (previous/"lookup.o").exists() else []
    subprocess.run([fc, "-I", previous, *flags, "-O0", "-fcheck=all", *stack, HERE/"l0_instances.f90",
                    previous/"oracle.o", previous/"candidate.o", *extra, *libs, "-o", exe], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)


def campaign(build, work, stride, mutations, overlay):
    pin, fc, flags, libs = build_parts(build)
    source = pin/f"modules/aerodyn/src/{MODULE}.f90"
    work.mkdir(parents=True)
    records = fixtures(source, work, stride)
    raw = source.read_text()
    if stride:
        anchor = "PUBLIC   :: AllBldNdOuts_SetParameters"
        if raw.count(anchor) != 1:
            raise ValueError("unexpected visibility block")
        raw = raw.replace(anchor, anchor+"\n   PUBLIC   :: BldNdOuts_SetOutParam")
        source = work/"stride.f90"
        source.write_text(raw)
    def run(*cmd):
        subprocess.run(cmd, cwd=work, check=True)
    run(sys.executable, HERE.parents[1]/"examples/fortran-kokkos/rename_modules.py",
        source, work/"oracle.f90", MODULE)
    run(fc, *flags, "-O3", "-c", "oracle.f90", "-o", "oracle.o")
    if overlay:
        source = HERE.parents[1]/f"src/modules/aerodyn/src/{MODULE}.f90"
        if stride:
            candidate = source.read_text()
            if candidate.count(anchor) != 1:
                raise ValueError("unexpected overlay visibility block")
            source = work/"candidate.f90"
            source.write_text(candidate.replace(anchor, anchor+"\n   PUBLIC   :: BldNdOuts_SetOutParam"))
    extra = build_nodal_cpp(work) if overlay == "on" else []
    defines = ["-DOPENFAST_KOKKOS"] if extra else []
    run(fc, *flags, *defines, "-O3", "-c", source, "-o", "candidate.o")
    undefined = subprocess.check_output(["nm", "-u", "candidate.o"], cwd=work, text=True)
    if ("ofk_nodal_channel_lookup" in undefined.split()) != bool(extra):
        raise ValueError("unexpected nodal lookup binding")
    run(fc, *flags, "-I", work, "-O0", "-fcheck=all", *(["-DSTRIDE"] if stride else []),
        "-c", HERE/"l0_selection.f90", "-o", "caller.o")
    def link(obj, exe):
        stack = ["-Wl,--stack,33554432"] if os.name == "nt" else []
        run(fc, *flags, *stack, "caller.o", "oracle.o", obj, *extra, *libs, "-o", exe)
    exe = work/"selection.exe"
    link("candidate.o", exe)
    symbols = subprocess.check_output(["nm","--defined-only",exe],text=True).lower()
    for suffix in ("","_ref"):
        name = f"__{MODULE.lower()}{suffix}_mod_allbldndouts_setparameters"
        if symbols.split().count(name) != 1:
            raise ValueError(f"unexpected symbol count for {name}")
    run(exe)
    verify(work, records)
    if mutations:
        for name, (before, after) in MUTATIONS.items():
            parent, body = raw.split("SUBROUTINE BldNdOuts_SetOutParam(", 1)
            if body.count(before) != 1:
                raise ValueError(f"mutation anchor {name}")
            dest = work/name
            dest.mkdir()
            (dest/"mut.f90").write_text(parent+"SUBROUTINE BldNdOuts_SetOutParam("+body.replace(before,after))
            subprocess.run([fc, *flags, "-O3", "-c", "mut.f90", "-o", "mut.o"], cwd=dest, check=True)
            link(dest/"mut.o", dest/"mut.exe")
            (dest/"cases.bin").write_bytes((work/"cases.bin").read_bytes())
            result = subprocess.run([dest/"mut.exe"], cwd=dest, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True, errors="replace")
            (dest/"failure.log").write_text(result.stdout)
            match = re.search(r"FAIL pair=\s*(\d+) field=(\w+)", result.stdout)
            if not result.returncode or not match or "selection mismatch" not in result.stdout:
                raise ValueError(f"undetected or unrelated failure: {name}")
            print(name, records[int(match[1])-1][0], match[2], flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--overlay", choices=["on", "off"])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--mutations", action="store_true")
    group.add_argument("--stride", action="store_true")
    group.add_argument("--instances-from", type=Path, help="public run directory for the same build")
    args = parser.parse_args()
    if args.overlay and (args.mutations or args.instances_from):
        parser.error("overlay applies to public and stride runs only")
    if args.instances_from:
        instances(args.build.resolve(), args.output.resolve(), args.instances_from.resolve())
    else:
        campaign(args.build.resolve(), args.output.resolve(), args.stride, args.mutations, args.overlay)
