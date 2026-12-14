#!/usr/bin/env python3
"""Apply the native Pulse commit hooks to an external miniaudio build copy."""
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("patch", type=Path)
    args = parser.parse_args()
    source, output, patch = (p.resolve() for p in
                             (args.source, args.output, args.patch))
    if source == output or source in output.parents:
        parser.error("the patched build copy must be outside the dependency source")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="native-audio-", dir=output.parent) as tmp:
        staging = Path(tmp)
        for name in ("miniaudio.c", "miniaudio.h", "LICENSE"):
            shutil.copyfile(source / name, staging / name)
        subprocess.run(["patch", "--batch", "-p1", "-i", str(patch)],
                       cwd=staging, check=True, capture_output=True, text=True)
        output.mkdir(exist_ok=True)
        for path in staging.iterdir():
            destination = output / path.name
            data = path.read_bytes()
            if not destination.exists() or destination.read_bytes() != data:
                destination.write_bytes(data)


if __name__ == "__main__":
    main()
