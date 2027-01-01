"""Synthetic CLI and producer mode controls. No comparison or compiler is run."""
import ast
from contextlib import redirect_stdout
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import workflow


class PendingWorkflowTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        module = self.root / "sample"
        module.mkdir()
        for file in ("module.toml", "symbols.csv"):
            (module / file).write_text("")
        self.argv = ["workflow.py", "pending", "sample", "a", "b", "c", "d"]

    def run_pending(self, report):
        with patch.object(workflow, "ROOT", self.root), patch("sys.argv", self.argv), \
             patch.object(workflow.source_review, "prepare_pending", return_value=report), \
             patch.object(workflow, "load", side_effect=AssertionError("unexpected ABI or compiler work")), \
             redirect_stdout(io.StringIO()) as stdout:
            status = workflow.main()
            return status, stdout.getvalue()

    def test_pending_cli_preserves_comparison_failure(self):
        status, out = self.run_pending(("sample", False, (), ()))
        self.assertEqual(status, 1)
        self.assertIn("非源码批准", out)
        self.assertIn("未通过", out)

    def test_pending_cli_regression_not_success_even_if_reported_passed(self):
        key = ("model", 1, 1, "plugin", "synthetic")
        status, out = self.run_pending(("sample", True, (("ordinary", key, "accepted-regression"),), ()))
        self.assertEqual(status, 1)
        self.assertIn("accepted-regression", out)

    def test_pending_cli_matching_is_still_not_approval(self):
        status, out = self.run_pending(("sample", True, (), ()))
        self.assertEqual(status, 0)
        self.assertIn("非源码批准", out)
        self.assertIn("仍待独立复审", out)

    def test_producer_selection_labels_are_unambiguous(self):
        tree = ast.parse(Path(__file__).with_name("functions.py").read_text())
        helper = next(node for node in tree.body if isinstance(node, ast.FunctionDef)
                      and node.name == "selection_mode")
        env = {}
        exec(compile(ast.Module(body=[helper], type_ignores=[]), "<selection helper>", "exec"), env)
        mode = env["selection_mode"]
        self.assertEqual([mode(c, p) for c in (False, True) for p in (False, True)],
                         ["default", "include-pending", "crt-only", "crt-only-include-pending"])
        # The actual report constructor must use this helper.
        self.assertTrue(any(isinstance(node, ast.keyword) and node.arg == "selection"
                            and isinstance(node.value, ast.Call)
                            and getattr(node.value.func, "id", None) == "selection_mode"
                            for node in ast.walk(tree)))
