import shutil
import sys
import zipfile
from pathlib import Path

if len(sys.argv) != 2:
    raise SystemExit("usage: make_archives.py TEST_VOLUME")
root = Path(sys.argv[1])
root.mkdir(parents=True, exist_ok=True)
for name in ("out", "evil-out", "sliced-out", "checkout-out", "cancel-out"):
    path = root / name
    if path.exists():
        shutil.rmtree(path)
for name in ("good.zip", "evil.zip", "escaped.txt", "checkout.zip", "cancel.zip"):
    path = root / name
    if path.exists():
        path.unlink()
with zipfile.ZipFile(root / "good.zip", "w", zipfile.ZIP_DEFLATED) as archive:
    archive.writestr("repo-main/", "")
    archive.writestr("repo-main/README.md", "# Fixture\n")
    archive.writestr("repo-main/src/hello.c", "int main(void){return 0;}\n")
with zipfile.ZipFile(root / "evil.zip", "w", zipfile.ZIP_DEFLATED) as archive:
    archive.writestr("../escaped.txt", "must not extract")
print("AmiWork ZIP fixtures created.")
