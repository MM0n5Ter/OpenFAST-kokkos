"""Compare saved OpenFAST binary outputs against a same-precision baseline."""

import argparse
from pathlib import Path
import struct

STOCK_CASE_OUTPUTS = {
    "ad_5MW_GSPotent": ("ad_driver.outb",),
    "ad_AWT_GSShadow": ("ad_driver.outb",),
    "ad_BAR_CombinedCases": tuple(f"ad_driver.{index}.outb" for index in range(1, 5)),
    "ad_BAR_RNAMotion": ("ad_driver.outb",),
    "ad_BAR_SineMotion": ("ad_driver.outb",),
    "ad_BAR_SineMotion_UA4_DBEMT3": ("ad_driver.outb",),
    "ad_MHK_RM1_Fixed": ("ad_driver.outb",),
    "ad_MHK_RM1_Floating": ("ad_driver.outb",),
    "ad_MultipleHAWT": ("ad_driver.T1.outb", "ad_driver.T2.outb"),
    "ad_timeseries_shutdown": ("ad_driver.outb",),
}


def read_payload(path):
    data = path.read_bytes()
    file_id, = struct.unpack_from("<h", data)
    if file_id not in (1, 2, 3, 4):
        raise ValueError(f"{path}: unsupported OpenFAST binary format {file_id}")
    name_width = struct.unpack_from("<h", data, 2)[0] if file_id == 4 else 10
    header_start = 4 if file_id == 4 else 2
    channels, samples = struct.unpack_from("<ii", data, header_start)
    desc_start = header_start + 24 + (0 if file_id == 3 else 8 * channels)
    desc_length, = struct.unpack_from("<i", data, desc_start)
    payload_start = desc_start + 4 + desc_length
    tail_length = 2 * (channels + 1) * name_width
    tail_length += samples * channels * (8 if file_id == 3 else 2)
    if file_id == 1:
        tail_length += 4 * samples
    if (min(channels, samples, desc_length) < 0 or name_width <= 0
            or len(data) - payload_start != tail_length):
        raise ValueError(f"{path}: invalid header or payload length")
    return data[:desc_start], data[payload_start:]


def output_paths(root):
    return {
        path.relative_to(root)
        for path in root.glob("*/ad_driver*.outb")
        if not path.stem.endswith("_ref")
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="baseline .outb file or modules/aerodyn directory")
    parser.add_argument("overlay", type=Path, help="overlay .outb file or modules/aerodyn directory")
    parser.add_argument("--stock-suite", action="store_true",
                        help="require all 14 outputs from the ten stock BEM/DBEMT decks")
    args = parser.parse_args()
    if args.baseline.suffix.lower() == ".outb" or args.overlay.suffix.lower() == ".outb":
        if args.stock_suite or any(path.suffix.lower() != ".outb" for path in (args.baseline, args.overlay)):
            parser.error("single-file comparison requires two .outb paths and no --stock-suite")
        try:
            expected = read_payload(args.baseline)
            actual = read_payload(args.overlay)
        except (OSError, ValueError, struct.error) as error:
            parser.exit(1, f"{error}\n")
        if actual != expected:
            parser.exit(1, "Binary payload differs.\n")
        print("Binary output matches after excluding the description.")
        return 0
    baseline = output_paths(args.baseline)
    overlay = output_paths(args.overlay)
    if not baseline:
        parser.exit(1, f"No AeroDyn driver outputs in {args.baseline}\n")
    required = {
        Path(case) / name for case, names in STOCK_CASE_OUTPUTS.items() for name in names
    } if args.stock_suite else set()
    for path in sorted(required - baseline):
        print(f"Missing required baseline output: {path}")
    for path in sorted(required - overlay):
        print(f"Missing required overlay output: {path}")
    for path in sorted(baseline - overlay):
        print(f"Missing overlay output: {path}")
    for path in sorted(overlay - baseline):
        print(f"Unexpected overlay output: {path}")
    differences = 0
    for path in sorted(baseline & overlay):
        try:
            expected = read_payload(args.baseline / path)
            actual = read_payload(args.overlay / path)
        except (OSError, ValueError, struct.error) as error:
            print(f"{path}: {error}")
            differences += 1
            continue
        if actual != expected:
            print(f"{path}: binary payload differs")
            differences += 1
    if baseline != overlay or required - baseline or required - overlay or differences:
        return 1
    print(f"All {len(baseline)} binary outputs match after excluding the description.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
