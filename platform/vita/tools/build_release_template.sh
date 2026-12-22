#!/bin/sh
# Run under WSL. Builds the experimental GXM 2D/3D runtime, the generic loader
# and the portable editor export template (vita_release.zip).
# Usage: build_release_template.sh <vitagl-root> <output-dir> [build-id] [--import <name>]...
set -eu

USE_MONO="${USE_MONO:-false}"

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
        python3 -m SCons "$@" \
            "cache_path=$SCONS_CACHE_PATH" \
            "cache_limit=${SCONS_CACHE_LIMIT:-3}"
    else
        python3 -m SCons "$@"
    fi
}

if is_true "$USE_MONO"; then
  	echo "Mono enabled"
else
  	echo "Mono disabled"
fi

usage() {
    echo "Usage: build_release_template.sh <vitagl-root-or-lib> [output-dir] [build-id] [--import <name>]..." >&2
    exit 1
}

imports=""
positional=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --import)
            shift 1
            [ "$#" -gt 0 ] || { echo "Missing argument after --import" >&2; exit 1; }
            if [ -z "$imports" ]; then
                imports="$1"
            else
                imports="$imports $1"
            fi
            shift 1
            ;;
        --)
            shift 1
            while [ "$#" -gt 0 ]; do
                positional="${positional:+$positional }$1"
                shift 1
            done
            ;;
        -*)
            echo "Unknown option: $1" >&2
            usage
            ;;
        *)
            positional="${positional:+$positional }$1"
            shift 1
            ;;
    esac
done

# Restore positional arguments in order: $1=vitagl, $2=output-dir, $3=build-id
# shellcheck disable=SC2086
set -- $positional

engine=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
vitagl=${1:-}
[ -n "$vitagl" ] || usage
[ -f "$vitagl" ] && vitagl=$(dirname -- "$vitagl")

default_out="$(dirname -- "$engine")/editor-vita-integrado"
[ "$(uname -s)" = "Darwin" ] && default_out="${default_out}-macos"
default_out="${default_out}/vita/templates"

work=${2:-$default_out}
build_id=${3:-godot4-psvita-release}
jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu)

export VITASDK=${VITASDK:-/usr/local/vitasdk}
mkdir -p "$work"
cd "$engine"

if is_true "$USE_MONO"; then
	run_scons platform=vita arch=arm32 target=template_release optimize=size \
		module_mono_enabled=yes disable_path_overrides=no vita_shared=yes \
		vita_gxm3d=yes vita_gl_root="$vitagl" -j"$jobs"
else
	run_scons platform=vita arch=arm32 target=template_release optimize=size \
		disable_path_overrides=no vita_shared=yes vita_gxm3d=yes vita_gl_root="$vitagl" -j"$jobs"
fi

cp bin/libgodot_gxm3d.so "$work/libgodot.so"
"$VITASDK/bin/arm-vita-eabi-strip" --strip-unneeded "$work/libgodot.so"

if [ -n "$imports" ]; then
    # shellcheck disable=SC2086
    set -- $imports
    python3 platform/vita/tools/verify_runtime.py "$work/libgodot.so" \
        --imports "$@" \
        --report "$work/runtime-validation.json"
else
    python3 platform/vita/tools/verify_runtime.py "$work/libgodot.so" \
        --report "$work/runtime-validation.json"
fi

cmake -S platform/vita/loader -B "$work/loader" \
    -DVITA_RUNTIME="$work/libgodot.so" \
    -DVITA_GAME_DATA="$engine/platform/vita/tests/mesh3d" \
    -DVITA_GL_ROOT="$vitagl" \
    -DVITA_GXM3D=ON -DVITA_TITLEID=GDVT00001 \
    -DVITA_RUNTIME_BUILD_ID="$build_id" \
    -DVITA_BOOT_ANIMATION="$engine/platform/vita/loader/boot_assets/custom_splash_960x544.dat"
cmake --build "$work/loader" -j"$jobs"
python3 platform/vita/tools/make_editor_template.py --rgba4444 "$work/loader/godot_loader.vpk" "$work/vita_release.zip"
