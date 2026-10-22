"""CLI-only C4D tests; no GUI automation or MCP connection is required."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import uuid


REPO = Path(__file__).resolve().parents[1]
REFUSAL_MARKER = "Cinecycles: render refused because the Cycles worker is not implemented."
LICENSE_PROMPT = "enter the license method:"


def module_exclusions(inherited, requested):
    """Keep inherited configuration; validate explicit module names, not paths."""
    for name in requested:
        if (not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", name)
                or name.lower().endswith((".dll", ".xdl64", ".exe"))):
            raise ValueError("Invalid --exclude-module name (no path or binary suffix): " + repr(name))
    result, seen = [], set()
    for name in [part.strip() for part in inherited.split(";") if part.strip()] + requested:
        if name.casefold() not in seen:
            seen.add(name.casefold())
            result.append(name)
    return result


def license_prompt(paths):
    for path in paths:
        if path.exists():
            with path.open("rb") as stream:
                stream.seek(max(0, path.stat().st_size - 16384))
                if LICENSE_PROMPT in stream.read().decode("utf-8", errors="replace").casefold():
                    return True
    return False


def plugin_binary(path):
    path = Path(path).resolve(strict=True)
    if path.is_file() and path.suffix.lower() == ".xdl64":
        return path
    candidates = list(path.glob("*.xdl64")) if path.is_dir() else []
    if len(candidates) != 1:
        raise ValueError("--plugin-path must be one DLL or its directory containing exactly one .xdl64")
    return candidates[0].resolve()


def run_process(command, directory, environment, timeout):
    """No shell evaluation, closed stdin, bounded wait, log streams to disk."""
    directory.mkdir(parents=True, exist_ok=False)
    stdout_path, stderr_path = directory / "stdout.log", directory / "stderr.log"
    start = time.monotonic()
    record = {"command": [str(item) for item in command], "timeout": False, "license_required": False,
              "stdout": str(stdout_path), "stderr": str(stderr_path)}
    with stdout_path.open("wb") as stdout, stderr_path.open("wb") as stderr:
        process = subprocess.Popen(
            record["command"], env=environment, cwd=directory,
            stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        deadline = start + timeout
        while process.poll() is None:
            record["license_required"] = license_prompt((stdout_path, stderr_path))
            remaining = deadline - time.monotonic()
            if record["license_required"] or remaining <= 0:
                # Only terminate our child. A license menu needs user setup,
                # never credentials entered by this test or a fabricated pass.
                record["timeout"] = not record["license_required"]
                process.kill()
                break
            try:
                process.wait(timeout=min(0.25, remaining))
            except subprocess.TimeoutExpired:
                pass
        record["exit_code"] = process.wait()
    record["license_required"] = record["license_required"] or license_prompt((stdout_path, stderr_path))
    record["seconds"] = round(time.monotonic() - start, 3)
    return record


def abnormal_exit(record):
    code = record.get("exit_code", -1)
    return record["timeout"] or record.get("license_required", False) or code < 0 or code >= 0x80000000


def read_logs(directory):
    return "\n".join(path.read_bytes().decode("utf-8", errors="replace")
                     for path in directory.glob("*.log"))


def render_command(executable, scene, output, log, plugin):
    # Maxon requires -nogui FIRST, including for the Cinema 4D.exe fallback.
    # Do not override -engine: that would hide the engine saved in a test scene.
    return [str(executable), "-nogui", "g_additionalModulePath=" + str(plugin.parent),
            "g_logfile=" + str(log), "-render", str(scene), "-frame", "0", "0", "1",
            "-oimage", str(output), "-omultipass", str(output.parent / "multipass"),
            "-oformat", "TIFF", "-oresolution", "32", "32"]


def evaluate_render(record, directory, expect_refusal):
    if record.get("license_required"):
        return "ERROR", "Cinema 4D requires CLI license setup; no render test completed"
    if abnormal_exit(record):
        return "ERROR", "Native crash or timeout; cannot count as an expected refusal"
    images = [p for p in directory.glob("frame*") if p.is_file()]
    if expect_refusal:
        multipass = [p for p in directory.glob("multipass*") if p.is_file()]
        if record["exit_code"] == 0 or REFUSAL_MARKER not in read_logs(directory) or images or multipass:
            return "FAIL", "Expected a nonzero exit, the Cinecycles refusal diagnostic, and no image"
        return "PASS", "Prototype explicitly refused rendering (worker unavailable)"
    valid_tiff = False
    if len(images) == 1:
        with images[0].open("rb") as image:
            valid_tiff = image.read(4) in (b"II*\x00", b"MM\x00*")
        valid_tiff = valid_tiff and images[0].stat().st_size > 8
    if record["exit_code"] != 0 or not valid_tiff:
        return "FAIL", "Expected exit 0 and one new nonempty TIFF image"
    return "PASS", "Render smoke test produced a TIFF (no pixel accuracy claim)"


def evaluate_unit(record, result_path):
    if record.get("license_required"):
        return "ERROR", "c4dpy requires CLI license setup; no Python test completed"
    if abnormal_exit(record) or not result_path.is_file():
        return "ERROR", "c4dpy crashed, timed out, or did not produce the Python completion report"
    try:
        report = json.loads(result_path.read_text(encoding="utf-8"))
    except (ValueError, OSError):
        return "ERROR", "Invalid Python completion report"
    if not report.get("complete") or report.get("tests_run", 0) < 1:
        return "ERROR", "No completed native Python tests"
    if record["exit_code"] != 0 or not report.get("successful"):
        return "FAIL", "Native Python tests failed; inspect stdout/stderr and unit-result.json"
    if report.get("skipped", 0):
        return "FAIL", "Required native tests were skipped"
    return "PASS", "Native Python API tests passed"


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--c4d-home", type=Path, default=os.environ.get("C4D_HOME"))
    parser.add_argument("--plugin-path", type=Path, required=True,
                        help="DLL or directory containing exactly one .xdl64")
    parser.add_argument("--c4dpy", type=Path, help="Override c4dpy.exe location")
    parser.add_argument("--commandline", type=Path, help="Commandline.exe or Cinema 4D.exe fallback")
    parser.add_argument("--exclude-module", action="append", default=[],
                        help="Opt-in diagnostic exclusion of a native module by name; repeatable")
    parser.add_argument("--scene", type=Path, action="append", default=[],
                        help="Repeat for multiple .c4d input scenes; originals are read only")
    parser.add_argument("--expect-render-failure", action="store_true",
                        help="Custom scenes must produce the specific prototype refusal diagnostic")
    parser.add_argument("--suite", choices=("unit", "render", "all"), default="all")
    parser.add_argument("--log-dir", type=Path, default=REPO / "build" / "logs" / "headless")
    parser.add_argument("--timeout", type=int, default=120, help="Seconds per process")
    args = parser.parse_args(argv)
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    if args.expect_render_failure and not args.scene:
        parser.error("--expect-render-failure requires at least one --scene")
    if not args.c4d_home and not (args.c4dpy and args.commandline):
        parser.error("Set C4D_HOME, pass --c4d-home, or specify both executable paths")
    return args


def main(argv=None):
    args = parse_args(argv)
    run_id = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8]
    directory = args.log_dir.resolve() / run_id
    directory.mkdir(parents=True, exist_ok=False)
    summary = {"run_id": run_id, "status": "ERROR", "checks": []}
    exit_code = 2
    try:
        excluded = module_exclusions(os.environ.get("g_moduleNegatives", ""), args.exclude_module)
        summary["runtime_configuration"] = {
            "excluded_modules": excluded,
            "scope": "restricted_modules" if excluded else "default_modules",
        }
        plugin = plugin_binary(args.plugin_path)
        c4dpy = (args.c4dpy or args.c4d_home / "c4dpy.exe").resolve(strict=True)
        commandline = (args.commandline or args.c4d_home / "Commandline.exe").resolve(strict=True)
        scenes = [path.resolve(strict=True) for path in args.scene]
        if any(not path.is_file() or path.suffix.lower() != ".c4d" for path in scenes):
            raise ValueError("Every --scene must be an existing .c4d file")
        summary["plugin"] = {"path": str(plugin), "sha256": hashlib.sha256(plugin.read_bytes()).hexdigest()}
        environment = os.environ.copy()
        if excluded:
            environment["g_moduleNegatives"] = ";".join(excluded)
        # Set before c4dpy starts; this is process-local, never a global env edit.
        environment["g_additionalModulePath"] = str(plugin.parent)
        environment["g_disableConsoleOutput"] = "false"
        environment["g_logfile"] = str(directory / "c4dpy-native.log")
        environment["PYTHONUNBUFFERED"] = "1"
        environment["PYTHONDONTWRITEBYTECODE"] = "1"
        result_path = directory / "unit-result.json"
        cmd = [str(c4dpy), str(REPO / "tests" / "headless" / "test_plugin.py"),
               "--plugin-file", str(plugin), "--result-json", str(result_path)]
        for scene in scenes:
            cmd.extend(("--scene", str(scene)))
        if args.suite != "unit" and not scenes:
            cmd.extend(("--fixture-dir", str(directory / "fixtures")))
        unit = run_process(cmd, directory / "python", environment, args.timeout)
        unit["status"], unit["reason"] = evaluate_unit(unit, result_path)
        unit["name"] = "python-api"
        summary["checks"].append(unit)
        if unit["status"] != "PASS":
            exit_code = 2 if unit["status"] == "ERROR" else 1
        else:
            if args.suite != "unit":
                jobs = ([{"path": str(p), "expect_refusal": args.expect_render_failure} for p in scenes]
                        if scenes else json.loads(result_path.read_text(encoding="utf-8"))["fixtures"])
                if not jobs:
                    raise ValueError("No integration scenes were produced")
                for index, job in enumerate(jobs):
                    render_dir = directory / ("render-%02d" % index)
                    cmd = render_command(commandline, Path(job["path"]), render_dir / "frame",
                                         render_dir / "c4d-render.log", plugin)
                    render = run_process(cmd, render_dir, environment, args.timeout)
                    render["status"], render["reason"] = evaluate_render(render, render_dir, job["expect_refusal"])
                    render["name"], render["scene"] = "render-%02d" % index, job["path"]
                    summary["checks"].append(render)
            statuses = {item["status"] for item in summary["checks"]}
            exit_code = 2 if "ERROR" in statuses else 1 if "FAIL" in statuses else 0
        summary["status"] = {0: "PASS", 1: "FAIL", 2: "ERROR"}[exit_code]
    except (OSError, ValueError) as exc:
        summary["error"] = str(exc)
    finally:
        summary["exit_code"] = exit_code
        (directory / "summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
        for item in summary["checks"]:
            print("%s %s: %s (process exit %s)" % (item["status"], item["name"], item["reason"], item["exit_code"]))
        if "error" in summary:
            print("ERROR: " + summary["error"])
        if summary.get("runtime_configuration", {}).get("excluded_modules"):
            print("Restricted module configuration; excluded: " + ";".join(summary["runtime_configuration"]["excluded_modules"]))
        print("%s. Report: %s" % (summary["status"], directory / "summary.json"))
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
