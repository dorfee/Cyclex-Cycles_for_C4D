"""Runner tests use real short-lived Python children, not a simulated c4d API."""
import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location(
    "headless_runner", Path(__file__).resolve().parents[2] / "tools" / "run_headless_tests.py")
runner = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(runner)


class RunnerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="cinecycles runner space ")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def record(self, code=0, timeout=False):
        return {"exit_code": code, "timeout": timeout}

    def test_plugin_path_requires_unambiguous_binary(self):
        binary = self.root / "plugin.xdl64"
        binary.write_bytes(b"test path only")
        self.assertEqual(runner.plugin_binary(binary), binary.resolve())
        self.assertEqual(runner.plugin_binary(self.root), binary.resolve())
        (self.root / "other.xdl64").touch()
        with self.assertRaises(ValueError):
            runner.plugin_binary(self.root)

    def test_command_preserves_spaces_and_scene_renderer(self):
        scene = self.root / "two words.c4d"
        cmd = runner.render_command(self.root / "Cinema 4D.exe", scene,
                                    self.root / "frame", self.root / "render.log",
                                    self.root / "plugin.xdl64")
        self.assertEqual(cmd[1], "-nogui")
        self.assertEqual(cmd[cmd.index("-render") + 1], str(scene))
        self.assertIn("g_additionalModulePath=" + str(self.root), cmd)
        self.assertIn("g_logfile=" + str(self.root / "render.log"), cmd)
        self.assertNotIn("-engine", cmd)

    def test_unit_exit_zero_without_completion_is_error(self):
        status, _ = runner.evaluate_unit(self.record(), self.root / "missing.json")
        self.assertEqual(status, "ERROR")

    def test_unit_report_and_native_exit_both_required(self):
        path = self.root / "result.json"
        report = {"complete": True, "tests_run": 4, "successful": True, "skipped": 0}
        path.write_text(json.dumps(report), encoding="utf-8")
        self.assertEqual(runner.evaluate_unit(self.record(), path)[0], "PASS")
        self.assertEqual(runner.evaluate_unit(self.record(0xC0000005), path)[0], "ERROR")
        report["skipped"] = 1
        path.write_text(json.dumps(report), encoding="utf-8")
        self.assertEqual(runner.evaluate_unit(self.record(), path)[0], "FAIL")
        report["tests_run"] = 0
        path.write_text(json.dumps(report), encoding="utf-8")
        self.assertEqual(runner.evaluate_unit(self.record(), path)[0], "ERROR")

    def test_license_failure_cannot_pass_expected_refusal(self):
        (self.root / "stdout.log").write_text("No license", encoding="utf-8")
        self.assertEqual(runner.evaluate_render(self.record(1), self.root, True)[0], "FAIL")

    def test_expected_refusal_rejects_crash_timeout_success_and_image(self):
        (self.root / "stdout.log").write_text(runner.REFUSAL_MARKER, encoding="utf-8")
        self.assertEqual(runner.evaluate_render(self.record(11), self.root, True)[0], "PASS")
        self.assertEqual(runner.evaluate_render(self.record(0xC0000005), self.root, True)[0], "ERROR")
        self.assertEqual(runner.evaluate_render(self.record(11, True), self.root, True)[0], "ERROR")
        self.assertEqual(runner.evaluate_render(self.record(), self.root, True)[0], "FAIL")
        (self.root / "frame.tif").write_bytes(b"unexpected image")
        self.assertEqual(runner.evaluate_render(self.record(11), self.root, True)[0], "FAIL")
        (self.root / "frame.tif").unlink()
        (self.root / "multipass0000.tif").write_bytes(b"unexpected multipass image")
        self.assertEqual(runner.evaluate_render(self.record(11), self.root, True)[0], "FAIL")

    def test_success_requires_fresh_tiff_and_successful_exit(self):
        self.assertEqual(runner.evaluate_render(self.record(), self.root, False)[0], "FAIL")
        image = self.root / "frame0000.tif"
        image.write_bytes(b"II*\x00" + b"\x00" * 20)
        self.assertEqual(runner.evaluate_render(self.record(), self.root, False)[0], "PASS")
        self.assertEqual(runner.evaluate_render(self.record(1), self.root, False)[0], "FAIL")
        image.write_bytes(b"not a TIFF")
        self.assertEqual(runner.evaluate_render(self.record(), self.root, False)[0], "FAIL")

    def test_real_child_gets_literal_arguments_environment_and_closed_stdin(self):
        literal = 'space & $value; "quotes"'
        env = os.environ.copy()
        env["CINECYCLES_RUNNER_TEST"] = "child-only"
        code = "import os,sys; print(repr(sys.argv[1])); print(os.environ['CINECYCLES_RUNNER_TEST']); print('EOF',repr(sys.stdin.read()))"
        log_dir = self.root / "child"
        record = runner.run_process([sys.executable, "-c", code, literal], log_dir, env, 5)
        self.assertEqual(record["exit_code"], 0)
        text = (log_dir / "stdout.log").read_text(encoding="utf-8")
        self.assertIn(repr(literal), text)
        self.assertIn("child-only", text)
        self.assertIn("EOF ''", text)
        self.assertNotIn("CINECYCLES_RUNNER_TEST", os.environ)

    def test_real_child_timeout_is_reported(self):
        record = runner.run_process([sys.executable, "-c", "import time; time.sleep(30)"],
                                    self.root / "timeout", os.environ.copy(), 0.2)
        self.assertTrue(record["timeout"])
        self.assertNotEqual(record["exit_code"], 0)

    def test_module_exclusions_preserve_inherited_order_and_deduplicate(self):
        self.assertEqual(
            runner.module_exclusions("existing;io_usd;;", ["io_usd", "IO_USD", "io_usd.module"]),
            ["existing", "io_usd", "io_usd.module"])
        self.assertEqual(runner.module_exclusions("", []), [])

    def test_module_exclusions_reject_paths_and_binary_suffixes(self):
        for name in ("", "../io_usd", "C:\\plugins\\usd", "io_usd.dll", "io_usd.xdl64", "a;b", ".."):
            with self.subTest(name=name), self.assertRaises(ValueError):
                runner.module_exclusions("", [name])

    def test_real_license_prompt_ends_before_timeout_and_cannot_pass(self):
        record = runner.run_process(
            [sys.executable, "-c", "import time; print('Enter the license method:', flush=True); time.sleep(30)"],
            self.root / "license-menu", os.environ.copy(), 5)
        self.assertTrue(record["license_required"])
        self.assertFalse(record["timeout"])
        self.assertLess(record["seconds"], 4)
        self.assertEqual(runner.evaluate_unit(record, self.root / "missing.json")[0], "ERROR")
        self.assertIn("license setup", runner.evaluate_unit(record, self.root / "missing.json")[1])
        self.assertEqual(runner.evaluate_render(record, self.root, True)[0], "ERROR")


if __name__ == "__main__":
    unittest.main(verbosity=2)
