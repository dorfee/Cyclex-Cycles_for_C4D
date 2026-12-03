"""Extract verified NVIDIA redistributables to a local, portable toolkit."""
import argparse
import hashlib
import json
import shutil
import urllib.request
import zipfile
from pathlib import Path

PACKAGES = {
    "cuda_nvcc": ("12.8.93", "9fdc70b4271ed9aad4d64cd7076a7d96ec36512d074b9995fe638de669197391"),
    "cuda_cudart": ("12.8.90", "4a39058fd8519444a81cfc7ae055d136f48d1a31ffa41ae255b35b2edd61e13b"),
    "cuda_cccl": ("12.8.90", "bd8548fa1ae82f92910bebc3079e14bd58c5a92aa64596d46bd610a478cb39d7"),
}
parser = argparse.ArgumentParser()
parser.add_argument("--directory", type=Path, required=True)
args = parser.parse_args()
root = args.directory.resolve()
archives = root / "downloads"
toolkit = root / "cuda-12.8"
archives.mkdir(parents=True, exist_ok=True)
toolkit.mkdir(parents=True, exist_ok=True)
manifest = []
for name, (version, expected) in PACKAGES.items():
    filename = f"{name}-windows-x86_64-{version}-archive.zip"
    url = f"https://developer.download.nvidia.com/compute/cuda/redist/{name}/windows-x86_64/{filename}"
    archive = archives / filename
    if not archive.exists():
        print(f"Downloading {name} {version}", flush=True)
        urllib.request.urlretrieve(url, archive)
    actual = hashlib.file_digest(archive.open("rb"), "sha256").hexdigest()
    if actual != expected:
        raise RuntimeError(f"Checksum mismatch: {archive}")
    print(f"Verified {name}; extracting", flush=True)
    with zipfile.ZipFile(archive) as zipped:
        for entry in zipped.infolist():
            relative = Path(*Path(entry.filename).parts[1:])
            if not relative.parts or entry.is_dir():
                continue
            if relative.name.startswith(("LICENSE", "EULA")):
                relative = Path("licenses") / name / relative
            destination = (toolkit / relative).resolve()
            if not destination.is_relative_to(toolkit):
                raise RuntimeError("Unsafe archive member")
            destination.parent.mkdir(parents=True, exist_ok=True)
            with zipped.open(entry) as source, destination.open("wb") as target:
                shutil.copyfileobj(source, target)
    manifest.append({"package": name, "version": version, "sha256": actual, "url": url})
(toolkit / "redistributables.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
print(f"Ready: {toolkit}", flush=True)
