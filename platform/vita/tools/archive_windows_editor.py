"""Archive only distributable files; exclude editor state and import caches."""
import argparse
import hashlib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
REPO_ROOT = Path(__file__).resolve().parents[3]

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, default=ROOT / "editor-vita-integrado")
source = parser.parse_args().source.resolve()

release = REPO_ROOT / "releases"
release.mkdir(parents=True, exist_ok=True)

name = "Godot-Vita-4.8-stable-Windows-x64"
destination = release / (name + ".zip")

files = [
    source / n
    for n in (
        "Godot4Vita.exe",
        "LEIA-ME.md",
        "TROFEUS.md",
        "RGBA4444.md",
        "LICENSE-Godot.txt",
        "COPYRIGHT.txt",
        "AUTHORS.md",
        "_sc_",
        "validation.json",
        "steam_api64.dll",
        "steam_api64.lib",
    )
    if (source / n).is_file()
]


def collect_dir(dir_name: str, keep_exports: bool = False) -> list[Path]:
    base = source / dir_name
    if not base.is_dir():
        return []
    collected = []
    for filepath in base.rglob("*"):
        if not filepath.is_file():
            continue
        if any(".previous-" in part or ".partial-" in part for part in filepath.parts):
            continue
        if not keep_exports and (".godot" in filepath.parts or filepath.suffix in (".import", ".uid")):
            continue
        collected.append(filepath)
    return collected


for directory in ("vita", "Exemplo", "Exports"):
    files.extend(collect_dir(directory, keep_exports=(directory == "Exports")))

files.extend(collect_dir("GodotSharp"))

with zipfile.ZipFile(destination, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for path in sorted(set(files)):
        archive.write(path, name + "/" + path.relative_to(source).as_posix())

with zipfile.ZipFile(destination) as archive:
    assert archive.testzip() is None
    assert not any("editor_data/" in n or "/Exemplo/.godot/" in n for n in archive.namelist())
    assert name + "/steam_api64.dll" in archive.namelist()
    assert name + "/steam_api64.lib" in archive.namelist()

digest = hashlib.sha256(destination.read_bytes()).hexdigest()
destination.with_suffix(".zip.sha256").write_text(digest + "  " + destination.name + "\n")
print(destination)
print(digest)
