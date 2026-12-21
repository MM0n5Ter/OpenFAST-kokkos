"""Export cumulative usage deltas for the four recorded translation turns only."""

import argparse
import hashlib
import json
from pathlib import Path

from tokens import aggregate

STAGES = [
    ("AeroAcoustics", 7, "TIPNOIS"),
    ("AeroAcoustics", 11, "Small procedures and composition"),
    ("AeroAcoustics", 15, "Full module and integration"),
    ("AeroDyn Setup / Linearization", 26, "Job 2 execution"),
]
KEYS = ("uncached_input_tokens", "cached_input_tokens", "output_tokens", "total_tokens")


def extract(log):
    with log.open() as f:
        session = json.loads(next(f))["payload"]["id"]
        if (
            hashlib.sha256(session.encode()).hexdigest()
            != "15c71a04b62cffb6a439d4ed2acc793568397986674aea4b6831eb4ada3e475d"
        ):
            raise ValueError("The selected turn numbers apply only to the original migration session")
    stages = []
    modules = {}
    for module, turn, stage in STAGES:
        with log.open() as f:
            delta = aggregate(f, turn, turn)
        row = {k: delta[k] for k in KEYS}
        if sum(row[k] for k in KEYS[:-1]) != row["total_tokens"]:
            raise ValueError(f"Counter mismatch for turn {turn}")
        stages.append(
            dict(
                module=module,
                turn=turn,
                stage=stage,
                start_utc=delta["start_utc"],
                through_utc=delta["through_utc"],
                **row,
            )
        )
        total = modules.setdefault(module, dict.fromkeys(KEYS, 0))
        for key in KEYS:
            total[key] += row[key]
    return dict(
        method="Differences in cumulative Codex counters over the listed migration turns, including in-turn validation. Excludes separate planning, later optimization, reporting, publication and benchmarking.",
        modules=modules,
        stages=stages,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    print(json.dumps(extract(args.log), indent=2))
