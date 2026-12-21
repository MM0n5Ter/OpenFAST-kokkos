"""Use one measured Kokkos configuration for each deck and panel count."""

from collections import defaultdict
from math import isfinite


def best_modes(performance):
    groups = defaultdict(dict)
    for row in performance:
        case, grid, mode = row["case"], row["grid"], row["mode"]
        if mode == "pin":
            continue
        value = float(row["median_ms"])
        if not isfinite(value) or value <= 0 or mode in groups[case, grid]:
            raise ValueError(f"Invalid timing for {case}/{grid}/{mode}")
        groups[case, grid][mode] = value
    if not groups or any(set(modes) != {"strict", "fast"} for modes in groups.values()):
        raise ValueError("Missing paired Kokkos timings")
    return {key: min(modes, key=modes.get) for key, modes in groups.items()}


def zero_core_errors(sensitivity, best, panels):
    """Return circulation error in percent, paired with each original OpenFAST run."""
    errors = {}
    for n in panels:
        mode = best["coupled", f"timed-p{n}"]
        matches = [
            float(row["gamma_rel_l2"])
            for row in sensitivity
            if int(row["panels"]) == n and row["mode"] == mode and float(row["core_m"]) == 0
        ]
        if len(matches) != 1 or not isfinite(matches[0]) or matches[0] < 0:
            raise ValueError(f"Expected one valid zero-core control for {n} panels, mode {mode}")
        errors[n] = 100 * matches[0]
    return errors
