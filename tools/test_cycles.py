"""Render a pinned Cycles XML scene on a required GPU backend; never fall back.

Local CI: prepare_cycles.ps1 -> build_cycles.ps1 -> this script.
Use fresh per-run folders. No Cinema 4D installation or CLI licence is needed.
This is a standalone renderer test, not evidence of working C4D integration.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


def positive(value):
    number = int(value)
    if number <= 0:
        raise argparse.ArgumentTypeError("must be positive")
    return number


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cycles", type=Path, required=True)
    parser.add_argument("--oiiotool", type=Path, required=True)
    parser.add_argument("--scene", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--device", choices=("OPTIX", "CUDA"), default="OPTIX")
    parser.add_argument("--samples", type=positive, default=64)
    parser.add_argument("--width", type=positive, default=800)
    parser.add_argument("--height", type=positive, default=500)
    parser.add_argument("--timeout", type=positive, default=180)
    args = parser.parse_args()
    root = args.output_dir.resolve()
    # Refuse stale output so a failed render can never pass on an earlier image.
    root.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    env["PATH"] = str(args.cycles.resolve().parent) + os.pathsep + env.get("PATH", "")
    env["LC_ALL"] = "C"
    started = time.monotonic()
    report = {"status": "ERROR", "scope": "standalone_cycles_gpu", "device": args.device,
              "c4d_verified": False, "commands": []}

    def run(name, argv):
        command = [str(item) for item in argv]
        report["commands"].append(command)
        with (root / f"{name}.log").open("w", encoding="utf-8") as log:
            result = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT,
                                    timeout=args.timeout, check=False,
                                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        text = (root / f"{name}.log").read_text(encoding="utf-8", errors="replace")
        if result.returncode:
            raise RuntimeError(f"{name} exited with {result.returncode}; see {name}.log")
        return text

    try:
        for path in (args.cycles, args.oiiotool, args.scene):
            if not path.is_file():
                raise FileNotFoundError(path)
        devices = run("devices", [args.cycles.resolve(), "--list-devices"])
        selected = re.findall(r"^\s*" + args.device + r"\s+(.+)$", devices, re.MULTILINE)
        if not selected:
            raise RuntimeError(f"Required {args.device} device unavailable")
        report["device_name"] = selected[0].strip()
        report["cycles_sha256"] = hashlib.file_digest(args.cycles.open("rb"), "sha256").hexdigest()
        report["scene"] = str(args.scene.resolve())
        report["scene_sha256"] = hashlib.file_digest(args.scene.open("rb"), "sha256").hexdigest()
        output = root / "render.exr"
        render_log = run("render", [args.cycles.resolve(), "--background", "--device", args.device,
                                  "--samples", args.samples, "--width", args.width,
                                  "--height", args.height, "--output", output,
                                  "--log-level", "info", args.scene.resolve()])
        if not output.is_file() or output.stat().st_size == 0:
            raise RuntimeError("Cycles returned without an image")
        if re.search(r"Failed to |Unknown device:|CUDA error|OPTIX_ERROR_", render_log, re.IGNORECASE):
            raise RuntimeError("Cycles reported a device/output error; inspect render.log")
        stats = run("image-stats", [args.oiiotool.resolve(), "--stats", output])
        if not re.search(rf"\b{args.width}\s+x\s+{args.height},\s+4 channel", stats):
            raise RuntimeError("Unexpected EXR dimensions or channels")
        for field in ("NanCount", "InfCount"):
            if not re.search(rf"Stats {field}:\s+0 0 0 0\s", stats):
                raise RuntimeError(f"Missing or invalid {field}")
        averages = re.search(r"Stats Avg:\s+([\d.eE+ -]+)", stats)
        if not averages or max(map(float, averages[1].split()[:3])) <= 0.001 or "Constant: No" not in stats:
            raise RuntimeError("Black or constant render")
        # A display-only preview, derived from the preserved linear EXR.
        run("preview", [args.oiiotool.resolve(), output, "--colorconvert", "linear", "sRGB",
                        "-d", "uint8", "-o", root / "render.png"])
        if not (root / "render.png").is_file():
            raise RuntimeError("PNG preview missing")
        report.update(status="PASS", width=args.width, height=args.height, samples=args.samples,
                      image_sha256=hashlib.file_digest(output.open("rb"), "sha256").hexdigest())
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        report["error"] = str(error)
    finally:
        report["elapsed_seconds"] = time.monotonic() - started
        (root / "result.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
