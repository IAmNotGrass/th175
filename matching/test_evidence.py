"""Negative controls for independent builds and historical image inventories."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import mock_open, patch

import project
import reproduce
from test_project import fixture


class Evidence(unittest.TestCase):
    def test_three_distinct_checks(self):
        a, b = b"test", b"test!"
        pin = reproduce.digest(a)
        good = reproduce.verdict(a, a, pin, a)
        self.assertTrue(good["passed"])
        self.assertTrue(good["reference_checked"])
        self.assertFalse(reproduce.verdict(a, a, pin)["reference_checked"])
        self.assertFalse(reproduce.verdict(a, a, reproduce.digest(b))["passed"])
        changed = reproduce.verdict(a, b, pin, a)
        self.assertFalse(changed["passed"])
        self.assertEqual(changed["repeat_offset"], 4)
        wrong = reproduce.verdict(a, a, pin, b)
        self.assertFalse(wrong["passed"])
        self.assertEqual(wrong["reference_offset"], 4)

    def test_cli_explicit_controls(self):
        data = b'[sample]\nformat="pe"\n'
        output = StringIO()
        synthetic = {"kind": "build-controls-only", "passed": True}
        with (patch.object(Path, "open", mock_open(read_data=data)) as opened,
              patch.object(reproduce, "run", return_value=synthetic) as run, redirect_stdout(output)):
            self.assertEqual(reproduce.main(["--controls", "fixture.toml", "--only", "sample",
                                             "--references", "empty"]), 0)
        opened.assert_called_once_with("rb")
        run.assert_called_once_with({"sample": {"format": "pe"}}, Path("empty"))
        self.assertEqual(json.loads(output.getvalue()), synthetic)

    def test_cli_help_and_missing_configuration(self):
        with (patch.object(Path, "open", side_effect=FileNotFoundError("synthetic")) as opened,
              patch.object(reproduce, "run") as run):
            with redirect_stdout(StringIO()), self.assertRaises(SystemExit) as help_result:
                reproduce.main(["--help"])
            self.assertEqual(help_result.exception.code, 0)
            opened.assert_not_called()
            with redirect_stderr(StringIO()) as errors, self.assertRaises(SystemExit) as failure:
                reproduce.main([])
            self.assertEqual(failure.exception.code, 2)
            self.assertIn("cannot read control configuration", errors.getvalue())
            run.assert_not_called()

    def test_cli_unknown_control_is_rejected(self):
        with (patch.object(Path, "open", mock_open(read_data=b'[sample]\nformat="pe"\n')),
              patch.object(reproduce, "run") as run, redirect_stderr(StringIO()) as errors):
            with self.assertRaises(SystemExit) as failure:
                reproduce.main(["--only", "missing"])
            self.assertEqual(failure.exception.code, 2)
            self.assertIn("unknown control: missing", errors.getvalue())
            run.assert_not_called()

    def test_missing_and_changed_baseline(self):
        controls = {"sample": {"format": "elf", "sha256": "0" * 64,
                               "path": "matching/fixture.c"}}
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            self.assertFalse(reproduce.run(controls, directory)["passed"])
            (directory / "sample").write_bytes(b"changed")
            report = reproduce.run(controls, directory)
            self.assertFalse(report["passed"])
            self.assertIn("digest changed", report["results"]["sample"]["error"])
            with self.assertRaisesRegex(ValueError, "empty"):
                reproduce.run({}, directory)

    def test_snapshot_differences(self):
        with tempfile.TemporaryDirectory() as tmp:
            a, b = Path(tmp) / "a", Path(tmp) / "b"
            a.mkdir()
            b.mkdir()
            name = "sample.avs"
            def report():
                return project.snapshot_comparison(a, b, [name])
            p = b / ("00000000_" + name)
            (a / p.name).write_bytes(fixture())
            self.assertEqual(report()["prior_missing"], [name])
            self.assertFalse(report()["identical"])
            p.write_bytes(fixture())
            self.assertTrue(report()["identical"])
            changed = bytearray(fixture())
            changed[136] ^= 1
            p.write_bytes(changed)
            self.assertEqual(report()["header_only_bytes"], {name: 1})
            self.assertFalse(report()["identical"])
            p.write_bytes(changed + b"tail")
            self.assertEqual(report()["other_changes"], [name])
            self.assertFalse(report()["identical"])
