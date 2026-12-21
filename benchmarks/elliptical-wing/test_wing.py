"""Small deterministic tests. The full check runs both binaries via evaluate.sh."""

import io
import json
import tempfile
import unittest
from pathlib import Path

import numpy as np

from analyze import CL, compare, wing_lift
from prepare import BLADE, CASES, RTEST, prepare
from tokens import aggregate
from pack import published_bytes, unpack
from selection import best_modes, zero_core_errors


class WingTests(unittest.TestCase):
    def test_publication_only_replaces_machine_paths(self):
        with tempfile.TemporaryDirectory() as tmp:
            raw = Path(tmp)
            run = raw / "driver/precision/runs/fast"
            run.mkdir(parents=True)
            cmd = run / "cmd.txt"
            record = {
                "argv": ["/build/tree/modules/aerodyn/aerodyn_driver", "ad_driver.dvr"],
                "environment": {"OFK_MODE": "fast"},
            }
            cmd.write_text(json.dumps(record))
            public = json.loads(published_bytes(cmd, raw))
            self.assertEqual(public["argv"], ["$PORT/modules/aerodyn/aerodyn_driver", "ad_driver.dvr"])
            self.assertEqual(public["environment"], record["environment"])
            log = run / "stdout.log"
            log.write_bytes(b"  - Directory: /local/path\nALL OK\n")
            self.assertEqual(
                published_bytes(log, raw), b"  - Directory: $WORK/driver/precision/runs/fast\nALL OK\n"
            )
            output = run / "ad_driver.outb"
            output.write_bytes(b"\x00\xff\x01")
            self.assertEqual(published_bytes(output, raw), output.read_bytes())

    def test_restore_preserves_existing_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = Path(tmp)
            with self.assertRaises(FileExistsError):
                unpack(Path(__file__).resolve().parent, dest)
            self.assertEqual(list(dest.iterdir()), [])

    def test_selection_follows_each_case_and_grid(self):
        rows = []
        for case, grid, strict, fast in [
            ("driver", "stock", 24, 23),
            ("coupled", "stock", 26, 27),
            ("driver", "timed-p20", 18, 19),
        ]:
            for mode, value in [("pin", 10), ("strict", strict), ("fast", fast)]:
                rows.append(dict(case=case, grid=grid, mode=mode, median_ms=str(value)))
        self.assertEqual(
            best_modes(rows),
            {("driver", "stock"): "fast", ("coupled", "stock"): "strict", ("driver", "timed-p20"): "strict"},
        )
        with self.assertRaises(ValueError):
            best_modes(rows[:-1])

    def test_zero_core_uses_matching_openfast_modes(self):
        best = {("coupled", "timed-p20"): "strict", ("coupled", "timed-p80"): "fast"}
        rows = [
            dict(panels="20", mode="strict", core_m="0.0", gamma_rel_l2="0.001"),
            dict(panels="80", mode="strict", core_m="0.0", gamma_rel_l2="0.005"),
            dict(panels="80", mode="fast", core_m="0.001", gamma_rel_l2="0.004"),
            dict(panels="80", mode="fast", core_m="0.0", gamma_rel_l2="0.002"),
        ]
        self.assertEqual(zero_core_errors(rows, best, (20, 80)), {20: 0.1, 80: 0.2})
        for invalid in [rows[:-1], rows + rows[-1:]]:
            with self.assertRaises(ValueError):
                zero_core_errors(invalid, best, (20, 80))

    def test_stock_deck_and_refinement(self):
        with tempfile.TemporaryDirectory() as tmp:
            for case, (source, _, _) in CASES.items():
                path = Path(tmp) / case
                prepare(path, case, kind="stock")
                for f in path.iterdir():
                    if f.name != "CMD":
                        self.assertEqual(f.read_bytes(), (RTEST / source / f.name).read_bytes())
                new = path / "refined"
                prepare(new, case, 80)
                a = np.loadtxt(new / BLADE, skiprows=6)
                self.assertEqual(len(a), 81)
                np.testing.assert_allclose(a[:, 0] + a[::-1, 0], 5.0)
                self.assertAlmostEqual(a[40, 5], 1.0)
                self.assertEqual(a[0, 4], 0 if case == "driver" else 90)
                self.assertIn(
                    "0.05",
                    next(
                        l
                        for l in (new / "Elliptic_OLAF.dat").read_text().splitlines()
                        if "CircSolvRelaxation" in l
                    ),
                )

    def test_force_rotation(self):
        columns = ["RtVAvgxh", "RtVAvgzh", "RtVAvgyh", "RtAeroFxh", "RtAeroFzh", "RtAeroFyh"]
        driver = wing_lift("driver", columns, np.array([[1, 0.1, 0, -0.1, 1, 0]]))
        coupled = wing_lift("coupled", columns, np.array([[1, 0, -0.1, -0.1, 0, -1]]))
        np.testing.assert_allclose(driver, coupled)
        self.assertAlmostEqual(CL, 0.4765302269111141, places=13)

    def test_schema_time_and_constant_reference(self):
        schema = (["Time", "Force"], ["s", "N"])
        a = np.array([[0.0, 0.0], [1.0, 0.0]])
        b = a.copy()
        b[1, 1] = 0.01
        m, _ = compare((schema, a), (schema, b))
        self.assertTrue(np.isinf(m[1]["max_rel"]))
        self.assertEqual(m[1]["vrmse"], "")
        with self.assertRaises(ValueError):
            compare((schema, a), ((["Time", "Lift"], schema[1]), a))
        b[1, 0] = 2
        with self.assertRaises(ValueError):
            compare((schema, a), (schema, b))

    def test_cumulative_tokens(self):
        stream = []
        for factor in (1, 3):
            for event in [
                {"type": "task_started"},
                {
                    "type": "token_count",
                    "info": {
                        "total_token_usage": dict(
                            input_tokens=10 * factor,
                            cached_input_tokens=8 * factor,
                            output_tokens=factor,
                            total_tokens=11 * factor,
                        )
                    },
                },
            ]:
                stream.append(
                    json.dumps(dict(type="event_msg", timestamp="2026-01-01T00:00:00Z", payload=event))
                )
        v = aggregate(io.StringIO("\n".join(stream)), 2)
        self.assertEqual((v["uncached_input_tokens"], v["total_tokens"]), (4, 22))


if __name__ == "__main__":
    unittest.main()
