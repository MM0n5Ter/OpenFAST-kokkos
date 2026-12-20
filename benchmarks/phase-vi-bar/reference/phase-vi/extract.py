"""Recreate the Sequence S comparison tables from DOE's archived workbook."""
from __future__ import annotations

import argparse
import csv
import gzip
import hashlib
import math
from pathlib import Path
import re
from statistics import mean
from urllib.request import urlopen

import xlrd


HERE = Path(__file__).resolve().parent
URL = "https://wdh.energy.gov/docs/projects/uae6/wt_loads_statistics.xls"
SHA256 = "8e1cfad21574aca8963b1eb73fc8c2e0c620006e81e6ee6ad733980da861d5f9"
ARCHIVE = HERE / "wt_loads_statistics.xls.gz"
# The four digits after the nominal wind speed encode the nominal yaw in degrees.
CAMPAIGN = re.compile(r"s(\d{2})0000(\d)", flags=re.IGNORECASE)
# Column, instrument ID and multiplier from the workbook units.
CONDITIONS = (
    ("vtun_ms", "VTUN", 1.0),
    ("rho_kg_m3", "RHOTUN", 1.0),
    ("rpm", "RPM", 1.0),
    ("yaw_deg", "YAWERR", 1.0),
    ("pitch_deg", "B1PITCH", 1.0),
)
LOADS = (
    ("power_kw", "ROTPOW", 1.0),
    ("torque_knm", "LSSTQCOR", 0.001),
    ("flap_knm", "B1RFB", 0.001),
)


def read_workbook(download):
    if download:
        with urlopen(URL, timeout=90) as response:
            data = response.read()
    else:
        data = gzip.decompress(ARCHIVE.read_bytes())
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("DOE workbook differs from the archived revision. Review before replacing.")
    if download:
        ARCHIVE.write_bytes(gzip.compress(data, compresslevel=9, mtime=0))
    return xlrd.open_workbook(file_contents=data, on_demand=True)


def campaigns(book):
    averages = book.sheet_by_name("ldsmean")
    deviations = book.sheet_by_name("ldsstdev")
    columns = averages.row_values(0)
    if columns != deviations.row_values(0):
        raise ValueError("Workbook sheet headings differ")

    def number(sheet, row, instrument):
        value = sheet.cell_value(row, columns.index(instrument))
        if not isinstance(value, (float, int)) or not math.isfinite(value) or value <= -99999:
            raise ValueError(f"Invalid {instrument} for {sheet.name}, row {row + 1}")
        return value

    seen = set()
    for row in range(1, averages.nrows):
        filename = str(averages.cell_value(row, 0))
        match = CAMPAIGN.fullmatch(filename)
        if not match:
            continue
        nominal = int(match[1])
        if filename in seen or filename != deviations.cell_value(row, 0):
            raise ValueError(f"Duplicate or unmatched trial {filename}")
        seen.add(filename)
        if averages.row_values(row)[1:5] != ["s", match[1], "0000", match[2]]:
            raise ValueError(f"Metadata conflict in trial {filename}")
        trial = {"campaign": filename, "excel_row": row + 1, "wind_ms": nominal}
        for key, instrument, scale in CONDITIONS + LOADS:
            trial[key] = number(averages, row, instrument) * scale
        for key, instrument, scale in LOADS:
            trial[key + "_sd"] = number(deviations, row, instrument) * scale
            if trial[key + "_sd"] < 0:
                raise ValueError(f"Negative standard deviation in trial {filename}")
        # Check units using Hand et al. Eq. 30. A mean product and a product of
        # means differ by the covariance, so keep the workbook's reported power.
        shaft_kw = trial["torque_knm"] * trial["rpm"] * math.pi / 30
        if abs(shaft_kw - trial["power_kw"]) > 0.01:
            raise ValueError(f"Torque, RPM and power inconsistent in trial {filename}")
        yield trial


def aggregate(trials):
    speeds = sorted({trial["wind_ms"] for trial in trials})
    if speeds != list(range(5, 26)) or len(trials) != 37:
        raise ValueError("Unexpected zero-yaw Sequence S coverage")
    for speed in speeds:
        rows = [trial for trial in trials if trial["wind_ms"] == speed]
        result = {"wind_ms": speed, "campaigns": len(rows)}
        for key, _, _ in CONDITIONS + LOADS:
            result[key] = mean(trial[key] for trial in rows)
        for key, _, _ in LOADS:
            samples = [trial[key] for trial in rows]
            result[key + "_min"] = min(samples)
            result[key + "_max"] = max(samples)
            # RMS within-run spread. Keep between-run differences separate.
            result[key + "_sd"] = math.sqrt(mean(trial[key + "_sd"] ** 2 for trial in rows))
        yield result


def write_table(name, rows):
    with (HERE / name).open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        for row in rows:
            writer.writerow({k: format(v, ".10g") if isinstance(v, float) else v for k, v in row.items()})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--download", action="store_true", help="Refresh the verified source from DOE")
    options = parser.parse_args()
    book = read_workbook(options.download)
    trials = list(campaigns(book))
    table = list(aggregate(trials))
    write_table("campaigns.csv", trials)
    write_table("measured.csv", table)
    print(f"Sequence S at zero yaw: {len(trials)} campaigns across {len(table)} nominal wind speeds.")


if __name__ == "__main__":
    main()
