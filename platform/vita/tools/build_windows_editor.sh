#!/usr/bin/env bash
set -euo pipefail

SOURCE="$(cd "$(dirname "$0")/../../.." && pwd)"
WORK="${VITA_EDITOR_BUILD_DIR:-/tmp/godot-vita-windows-editor}"
JOBS="${JOBS:-$(nproc 2>/dev/null)}"
SDK_DIR="${SDK_DIR:-$SOURCE/sdk}"
GODOTSHARP_DIR="${GODOTSHARP_DIR:-}"

USE_MONO="${USE_MONO:-false}"
COMPILE_MONO="${COMPILE_MONO:-true}"

is_true() {
    local val
    val="$(printf '%s' "${1:-}" | tr '[:upper:]' '[:lower:]')"
    case "$val" in
        1|true|yes|on) return 0 ;;
        *) return 1 ;;
    esac
}

run_scons() {
    if [ -n "${SCONS_CACHE_PATH:-}" ]; then
        command scons "$@" \
            "cache_path=$SCONS_CACHE_PATH" \
            "cache_limit=${SCONS_CACHE_LIMIT:-3}"
    else
        command scons "$@"
    fi
}

if is_true "$USE_MONO"; then
    echo "Mono enabled"
else
    echo "Mono disabled"
fi

mkdir -p "$WORK"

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

GODOTSHARP_SOURCE=""

if is_true "$USE_MONO"; then
    run_scons platform=windows target=editor \
        arch=x86_64 optimize=size debug_symbols=no \
        vulkan=no d3d12=no opengl3=yes lto=none \
        module_mono_enabled=yes \
        "-j${JOBS}"

    if [ -d "$SDK_DIR" ]; then
        cp -R "$SDK_DIR/." "$WORK/bin/"
    fi

    MONO_BIN="$WORK/bin/godot.windows.editor.x86_64.mono.exe"

    if [ ! -f "$MONO_BIN" ]; then
        echo "ERROR: Windows Mono editor was not produced." >&2
        ls -la "$WORK/bin" >&2 || true
        exit 1
    fi

    if is_true "$COMPILE_MONO"; then
        echo "Generating Mono glue and managed assemblies locally."

        "$MONO_BIN" --headless \
            --generate-mono-glue modules/mono/glue

        python3 modules/mono/build_scripts/build_assemblies.py \
            --godot-output-dir=./bin \
            --godot-platform=windows

        GODOTSHARP_SOURCE="$WORK/bin/GodotSharp"
    else
        echo "Using externally built Windows GodotSharp."

        GODOTSHARP_SOURCE="$GODOTSHARP_DIR"

        if [ -z "$GODOTSHARP_SOURCE" ] || \
           [ ! -d "$GODOTSHARP_SOURCE/Api" ] || \
           [ ! -d "$GODOTSHARP_SOURCE/Tools" ]; then
            echo "ERROR: A valid prebuilt GodotSharp directory is required." >&2
            echo "GODOTSHARP_DIR=$GODOTSHARP_DIR" >&2
            exit 1
        fi
    fi

else
    run_scons platform=windows target=editor \
        arch=x86_64 optimize=size debug_symbols=no \
        vulkan=no d3d12=no opengl3=yes lto=none \
        "-j${JOBS}"
fi

OUT_DIR="$SOURCE/../editor-vita-integrado"
mkdir -p "$OUT_DIR"

if is_true "$USE_MONO"; then
    cp "$MONO_BIN" "$OUT_DIR/Godot4Vita.exe"

    mkdir -p "$OUT_DIR/GodotSharp"
    cp -R "$GODOTSHARP_SOURCE/." "$OUT_DIR/GodotSharp/"
else
    cp bin/godot.windows.editor.x86_64.exe "$OUT_DIR/Godot4Vita.exe"
fi

if [ -d "$SDK_DIR" ]; then
    cp -R "$SDK_DIR/." "$OUT_DIR/"
fi
