"""Use disposable variants of the frozen source to verify L0 sensitivity."""
import argparse
from pathlib import Path
import subprocess
import sys

CASES = (
    ("tower-index", "j = p%TwOutNd(beta)", "j = beta", "tower_node_gather"),
    ("tower-frame", "matmul( u%TowerMotion%Orientation(:,:,j) , RotInflow",
     "matmul( transpose(u%TowerMotion%Orientation(:,:,j)) , RotInflow", "tower_node_gather"),
    ("clearance-gate", "if (allocated(m%TwrClrnc)) then",
     "if (allocated(m%TwrClrnc) .and. allocated(m%GSClrnc)) then", "clearance_allocation"),
    ("rotor-limit", "abs( m%V_dot_x ) < 0.04_ReKi",
     "abs( m%V_dot_x ) <= 0.04_ReKi", "rotor_coefficient_threshold"),
    ("fvw-tsr-limit", "EqualRealNos( REAL(m%V_dot_x, SiKi), 0.0_SiKi )",
     "EqualRealNos( 0.0_SiKi, 0.0_SiKi )", "fvw_wing_map_and_skew"),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin_build", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    source = here.parents[1] / "deps/openfast/modules/aerodyn/src/AeroDyn_IO.f90"
    text = source.read_text()
    start = text.index("SUBROUTINE Calc_WriteOutput(")
    end = text.index("END SUBROUTINE Calc_WriteOutput", start)
    args.destination.mkdir(parents=True)

    for label, old, new, expected in CASES:
        body = text[start:end]
        if old not in body:
            raise ValueError(f"No target for {label}")
        candidate = args.destination / f"{label}.f90"
        candidate.write_text(text[:start] + body.replace(old, new, 1) + text[end:])
        log = subprocess.run([sys.executable, "-B", here / "run_l0.py", args.pin_build,
                              args.destination / label, "--candidate", candidate],
                             capture_output=True, text=True)
        output = log.stdout + log.stderr
        (args.destination / f"{label}.log").write_text(output)
        if log.returncode == 0 or f"{expected} :" not in output:
            raise RuntimeError(f"Mutation {label} did not hit the intended check:\n{output}")
        print(f"DETECTED {label} ({expected})", flush=True)


if __name__ == "__main__":
    main()
