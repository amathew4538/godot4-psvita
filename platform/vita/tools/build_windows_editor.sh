#!/usr/bin/env bash
set -euo pipefail
SOURCE="$(cd "$(dirname "$0")/../../.." && pwd)"
WORK="${VITA_EDITOR_BUILD_DIR:-/tmp/godot-vita-windows-editor}"
JOBS="${JOBS:-$(nproc 2>/dev/null)}"
SDK_DIR="${SDK_DIR:-$SOURCE/sdk}"

USE_MONO="${USE_MONO:-false}"

is_true() {
	local val
	val="$(printf '%s' "${1:-}" | tr '[:upper:]' '[:lower:]')"
	case "$val" in
		1|true|yes|on) return 0 ;;
		*) return 1 ;;
	esac
}

if is_true "$USE_MONO"; then
  	echo "Mono enabled"
else
  	echo "Mono disabled"
fi

mkdir -p "$WORK"

# Isolate generated headers and objects from the Vita runtime checkout.
tar -C "$SOURCE" \
	--exclude=.git \
	--exclude=bin \
	--exclude='*.o' \
	--exclude='*.a' \
	--exclude='*.so' \
	--exclude='*.gen.*' \
	--exclude='.scons*' \
	-cf - . | tar -C "$WORK" -xf -

cd "$WORK"
export GODOT_VERSION_STATUS=stable
export BUILD_NAME=vita_editor

if is_true "$USE_MONO"; then
	scons platform=windows target=editor \
		arch=x86_64 optimize=size debug_symbols=no \
		vulkan=yes d3d12=yes opengl3=yes lto=none \
		module_mono_enabled=yes \
		"-j${JOBS}"

	cp -R "$SDK_DIR/." "$WORK/bin"

	MONO_BIN="$(ls -1dt "$WORK"/bin/*.mono.exe 2>/dev/null | head -n 1 || true)"

	if [ -z "$MONO_BIN" ]; then
		echo "Error: Couldn't find mono editor in $WORK/bin" >&2
		ls -la "$WORK/bin" >&2 || true
		exit 1
	fi

	"$MONO_BIN" --headless --generate-mono-glue modules/mono/glue

	./modules/mono/build_scripts/build_assemblies.py --godot-output-dir=./bin
else
	scons platform=windows target=editor \
		arch=x86_64 optimize=size debug_symbols=no \
		vulkan=yes d3d12=yes opengl3=yes lto=none \
		"-j${JOBS}"
fi

OUT_DIR="$SOURCE/../editor-vita-integrado"
mkdir -p "$OUT_DIR"

if is_true "$USE_MONO"; then
	cp "$MONO_BIN" "$OUT_DIR/Godot4Vita.exe"
	cp -r bin/GodotSharp/. "$OUT_DIR/GodotSharp/"
else
	cp bin/godot.windows.editor.x86_64.exe "$OUT_DIR/Godot4Vita.exe"
fi

if is_true "$USE_MONO"; then
	cp -r bin/GodotSharp/. "$SOURCE/../editor-vita-integrado/GodotSharp/"
fi

if [ -d "$SDK_DIR" ]; then
	cp -r "$SDK_DIR/." "$OUT_DIR/"
fi
