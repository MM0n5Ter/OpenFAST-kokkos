"""Check the public GNU Fortran ABI, frozen fallbacks and oracle isolation."""
import argparse
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
FILE = Path("modules/aerodyn/src/AirfoilInfo.f90")
PIN = ROOT / "deps/openfast" / FILE
PORT = ROOT / "src" / FILE
ENTRY = ("AFI_Init", "AFI_ComputeAirfoilCoefs", "AFI_ComputeUACoefs",
         "AFI_WrHeader", "AFI_WrData", "AFI_WrTables")


def check(condition, description):
    if not condition:
        raise SystemExit(description)


def preprocess(fc, source, flags):
    output = subprocess.check_output([fc, "-E", "-cpp", "-P", *["-D" + flag for flag in flags], source],
                                     text=True)
    return "\n".join(line.rstrip() for line in output.splitlines() if line.strip())


def interface(source):
    source = re.sub(r"!.*", "", source)
    source = re.sub(r"&\s*\n\s*&?", "", source)
    public = set(re.findall(r"(?im)^\s*public\s*::\s*(\w+)", source.split("MODULE AirfoilInfo\n")[-1]))
    check(public == set(ENTRY), f"Unexpected public AFI names: {public}")
    result = {}
    for entry in ENTRY:
        match = re.search(r"(?im)^\s*subroutine\s+" + entry + r"\s*\(([^)]*)\)", source)
        check(match, f"Missing {entry}")
        result[entry] = [name.strip().lower() for name in match.group(1).split(",")]
    return result


def symbols(archive):
    return subprocess.check_output(["nm", "-g", archive], text=True)


def mod_symbols(build):
    text = symbols(build / "modules/aerodyn/libbasicaerolib.a")
    return set(re.findall(r"\b[TDSBR] _*airfoilinfo_MOD_(\w+)", text))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fc", default="gfortran")
    for name in ("l0", "baseline", "off", "on", "single"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    dp, kk, active = "OPENFAST_DOUBLE_PRECISION", "OPENFAST_KOKKOS", "OFK_AFI_ENABLED"
    fallbacks = {"Kokkos off": [dp, active], "single precision": [kk, active],
                 "shared build before opt-in": [dp, kk]}
    for name, flags in fallbacks.items():
        check(preprocess(args.fc, PIN, flags) == preprocess(args.fc, PORT, flags), f"Changed fallback: {name}")
    expected = interface(preprocess(args.fc, PIN, [dp]))
    check(interface(preprocess(args.fc, PORT, [dp, kk, active])) == expected, "Public argument mismatch")
    original = mod_symbols(args.baseline)
    check(len(original) >= len(ENTRY), "No GNU Fortran AFI symbols in baseline")
    for name in ("on", "off", "single"):
        actual = mod_symbols(getattr(args, name))
        check(original == actual, f"{name}: unmatched AFI symbols {original ^ actual}")
    check("ofk_afi_" not in symbols(args.l0 / "libafi_ref.a"), "Oracle references the candidate")
    calls = sorted(set(re.findall(r"\bU _?(ofk_afi_\w+)", symbols(args.l0 / "libafi_current.a"))))
    required = {"ofk_afi_setup", "ofk_afi_polar", "ofk_afi_parameters", "ofk_afi_select",
                "ofk_afi_parse_polar", "ofk_afi_build_splines"}
    check(required.issubset(calls), "Missing candidate calls")
    check(required.issubset(set(re.findall(r"\bU _?(ofk_afi_\w+)", symbols(
        args.on / "modules/aerodyn/libbasicaerolib.a")))), "Integration build lacks AFI bindings")
    print(json.dumps({"public_arguments": expected, "matching_fallbacks": list(fallbacks),
                      "matched_afi_module_symbols": sorted(original), "oracle_uses_port": False,
                      "bindings": calls}, indent=2))


if __name__ == "__main__":
    main()
