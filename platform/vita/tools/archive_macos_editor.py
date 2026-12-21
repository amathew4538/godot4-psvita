"""Archive only distributable macOS app bundle files; exclude editor state and import caches."""

import argparse
import hashlib
import os
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
REPO_ROOT = Path(__file__).resolve().parents[3]

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, default=ROOT / "editor-vita-integrado-macos")
parser.add_argument("--release-name", default="Godot-Vita-4.8-stable-macOS")
parser.add_argument("--app-bundle", default="Godot4Vita.app")
parser.add_argument("--exe-name", default=None)
args = parser.parse_args()

source = args.source.resolve()
release = REPO_ROOT / "releases"
release.mkdir(parents=True, exist_ok=True)

name = args.release_name
destination = release / f"{name}.zip"

top_level_candidates = [
    "LEIA-ME.md",
    "TROFEUS.md",
    "RGBA4444.md",
    "LICENSE-Godot.txt",
    "COPYRIGHT.txt",
    "AUTHORS.md",
    "_sc_",
    "validation.json",
]
if args.exe_name:
    top_level_candidates.insert(0, args.exe_name)

entries: list[Path] = []
for filename in top_level_candidates:
    candidate = source / filename
    if candidate.exists():
        entries.append(candidate)


def collect_tree(base_dir: Path, keep_godot_cache: bool = False) -> list[Path]:
    collected: list[Path] = []
    if not base_dir.exists():
        return collected
    for root_str, dirs, files in os.walk(base_dir, followlinks=False):
        root_path = Path(root_str)
        dirs[:] = [
            d
            for d in dirs
            if d != "__MACOSX"
            and not d.startswith(".previous-")
            and not d.startswith(".partial-")
            and (keep_godot_cache or d != ".godot")
        ]
        for d in list(dirs):
            d_path = root_path / d
            if d_path.is_symlink():
                collected.append(d_path)
                dirs.remove(d)
        for filename_in_array in files:
            if filename_in_array == ".DS_Store":
                continue
            if ".previous-" in filename_in_array or ".partial-" in filename_in_array:
                continue
            file_path = root_path / filename_in_array
            if not keep_godot_cache and (
                ".godot" in file_path.parts or file_path.suffix in (".import", ".uid")
            ):
                continue
            collected.append(file_path)
    return collected


app_dir = source / args.app_bundle if args.app_bundle else None
if app_dir and app_dir.exists():
    entries.extend(collect_tree(app_dir, keep_godot_cache=True))

for directory in ("vita", "Exemplo", "Exports"):
    entries.extend(collect_tree(source / directory, keep_godot_cache=(directory == "Exports")))

entries.extend(collect_tree(source / "GodotSharp", keep_godot_cache=True))

unique_entries = sorted(set(entries), key=lambda p: p.relative_to(source).as_posix())

with zipfile.ZipFile(
    destination, "w", zipfile.ZIP_DEFLATED, compresslevel=6
) as archive:
    for path in unique_entries:
        arcname = f"{name}/{path.relative_to(source).as_posix()}"
        if path.is_symlink():
            info = zipfile.ZipInfo(arcname)
            info.create_system = 3
            info.external_attr = 0o120777 << 16
            archive.writestr(info, os.readlink(path).encode("utf-8"))
        else:
            archive.write(path, arcname)

with zipfile.ZipFile(destination) as archive:
    assert archive.testzip() is None
    names = archive.namelist()
    assert not any(
        "editor_data/" in n or "/Exemplo/.godot/" in n or "/.DS_Store" in n
        for n in names
    )

DIGEST = hashlib.sha256(destination.read_bytes()).hexdigest()
destination.with_suffix(".zip.sha256").write_text(
    f"{DIGEST}  {destination.name}\n", encoding="utf-8"
)
print(destination)
print(DIGEST)
