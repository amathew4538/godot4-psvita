"""Assemble portable macOS editor support files beside Godot4Vita.app."""

import os
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
SOURCE = ROOT / "godot4-psvita/platform/vita/editor/addons/psvita"
OUT = ROOT / "editor-vita-integrado-macos"
SUPPORT = OUT / "vita"
SUPPORT.mkdir(parents=True, exist_ok=True)

BASE_DIR_EXPR = (
    '(OS.get_executable_path().get_base_dir().path_join("../../..") '
    'if OS.get_name() == "macOS" and "/Contents/MacOS" in OS.get_executable_path() '
    "else OS.get_executable_path().get_base_dir())"
)

for name in (
    "platform.gd",
    "defaults_inspector.gd",
    "trophy_tools.gd",
    "trophy_panel.gd",
):
    text = (SOURCE / name).read_text(encoding="utf-8")
    text = text.replace("const TEMPLATE =", "static var TEMPLATE =")
    text = text.replace("const DEFAULT_DIR =", "static var DEFAULT_DIR =")
    text = re.sub(
        r'"res://addons/psvita/([^"\n]*)"',
        lambda m: f'({BASE_DIR_EXPR}).simplify_path().path_join("vita/{m[1]}")',
        text,
    )
    if name == "defaults_inspector.gd":
        text = text.replace(
            "Populate Release, Icon, Background, and Startup using the provided template and default images.",
            "Restores the defaults included in the editor. Empty fields automatically use these files.",
        )
        text = text.replace(
            'preset.set("custom_template/release", VitaPlatform.TEMPLATE)',
            'preset.set("custom_template/release", "")',
        )
        text = text.replace(
            "preset.set(key, VitaPlatform.default_asset_path(key))",
            'preset.set(key, "")',
        )
    (SUPPORT / name).write_text(text, encoding="utf-8")

for name in ("defaults", "previews"):
    src_dir = SOURCE / name
    if src_dir.exists():
        shutil.copytree(src_dir, SUPPORT / name, dirs_exist_ok=True)

icon_src = SOURCE / "iconGodotPSV.png"
if icon_src.exists():
    shutil.copy2(icon_src, SUPPORT / "iconGodotPSV.png")

(SUPPORT / "templates").mkdir(exist_ok=True)
template_override = os.environ.get("VITA_RELEASE_TEMPLATE")
template_src = (
    Path(template_override)
    if template_override
    else ROOT / "editor-vita/ProjetoVita/addons/psvita/templates/vita_release.zip"
)
if template_src.exists():
    shutil.copy2(template_src, SUPPORT / "templates/vita_release.zip")
elif template_override:
    raise FileNotFoundError(f"Vita release template not found: {template_src}")

for source, destination in (
    ("LICENSE.txt", "LICENSE-Godot.txt"),
    ("COPYRIGHT.txt", "COPYRIGHT.txt"),
    ("AUTHORS.md", "AUTHORS.md"),
):
    src_file = ROOT / "godot4-psvita" / source
    if src_file.exists():
        shutil.copy2(src_file, OUT / destination)

(OUT / "_sc_").touch(exist_ok=True)
print(OUT)
