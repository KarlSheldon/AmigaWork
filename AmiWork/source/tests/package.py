#!/usr/bin/env python3
from pathlib import Path
import hashlib
import shutil
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src" / "AmiWork"
DEST = ROOT / "deliverables" / "GoogleDrive" / "AmigaWork"
EXE = ROOT / "build" / "AmiWork-tests" / "AmiWork.exe"
refresh = len(sys.argv) == 2 and sys.argv[1] == "--refresh"
if DEST.exists() and not refresh:
    raise SystemExit("Refusing to overwrite existing delivery: " + str(DEST))
DEST.mkdir(parents=True, exist_ok=True)
shutil.copy2(EXE, DEST / "AmiWork.exe")
shutil.copytree(SRC, DEST / "source", ignore=shutil.ignore_patterns("__pycache__", "*.pyc", "*.exe"),
                dirs_exist_ok=refresh)
for name in ("README.md", "LICENSE", "THIRD-PARTY-NOTICES.txt", "VERIFICATION.txt"):
    shutil.copy2(SRC / name, DEST / name)
with zipfile.ZipFile(DEST / "AmiWork-source.zip", "w", zipfile.ZIP_DEFLATED) as archive:
    for path in sorted((DEST / "source").rglob("*")):
        if path.is_file():
            archive.write(path, "AmiWork-source/" + path.relative_to(DEST / "source").as_posix())
lines = []
for path in sorted(DEST.iterdir()):
    if path.is_file() and path.name != "SHA256SUMS.txt":
        digest = hashlib.sha256()
        with path.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(block)
        lines.append(digest.hexdigest() + "  " + path.name)
(DEST / "SHA256SUMS.txt").write_bytes(("\n".join(lines) + "\n").encode("ascii"))
print("Created verified delivery tree:", DEST)
for path in sorted(DEST.iterdir()):
    if path.is_file():
        print(path.name, path.stat().st_size)
