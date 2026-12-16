# Godot 4.8-stable — PlayStation Vita

**Read this in other languages:** [English](README.md) | [Português](README.pt-BR.md)

An experimental port using VitaGL and a `libgodot.so` loader. The immediate goal
is a functional 2D template. The current plan, supporting evidence, and
acceptance criteria can be found in [ROADMAP.md](ROADMAP.md), last revised on 2026-10-10.

## Current Status

The main README documents the boot process, server initialization, the main loop,
and the display of a logo on the Vita. These are historical results and do not
constitute a certification of the current checkout. There are local modifications
to shaders, the heap, a VitaGL patch, and a UBO probe.

The corrected probe, `ubo-20261010T223545Z`, returns a **PASS** on the Vita for
both base and range, with the two correct payloads verified against the
manifest. The `CanvasData` bridge has been implemented with explicit uploads
following shader binding and has been successfully compiled for the Vita. All
three test cases from the [Canvas State Probe](tools/canvas_state_probe/README.md)
passed on the device, yielding pixels with the exact expected colors and no GL
errors. Other flattened blocks still require handling; the full 2D canvas system
is not yet considered validated.

On 2026-10-10, a new probe was compiled and verified by checking the written
bytes; the loader also compiled and linked successfully using the same library.
See the [build and test instructions](tools/ubo_binding_probe/README.md).
The hardware **PASS** applies specifically to the UBO probe, not to the canvas
system or a full engine build.

On 2026-10-11, the updated runtime was linked, validated, and packaged with a
`ColorRect` scene (`colorrect-20261011T135110Z`, application ID `GDCT40001`). The 650 imports and the VPK content have passed local checks. Boot and rendering tests for this version on the Vita are still pending; see the ROADMAP.

## Architecture and Files

| Area | Location | Responsibility |
| --- | --- | --- |
| Platform | `os_vita.*`, `display_server_vita.*`, `gl_manager_vita.*` | OS, fixed window, context, and loop |
| Devices | `audio_driver_vita.*`, `joypad_vita.*` | Audio and controls; to be validated via integration testing |
| Build | `detect.py`, `SCsub` | Toolchain and PIC generation for `bin/libgodot.so` |
| Executable | `loader/` | Loads `.so`, resolves imports, and packages the test project |
| Renderer | `../../drivers/gles3/` | Adapted compatibility layer; translates ES3 to VitaGL/Cg |
| GL Compatibility | `platform_gl.h` | Shims; includes empty functions for features not yet mapped to ES3 equivalents |
| VitaGL | `vitagl/` | Patches and dependency notes |
| Diagnostics | `tools/` | Probes and dump analysis |

## Build and Validation

Refer to the [current runtime build instructions](BUILDING.md) and the [VitaGL notes](vitagl/README.md). SCons now generates `bin/libgodot.so` using `vita_shared=yes` and an explicit `vita_gl_root`. The packager script, `tools/package_runtime.py`, verifies the ELF file and its imports, requiring the specified runtime and dependencies to be present before generating the VPK (which contains a `ColorRect` scene). Note that older logs mentioning the absence of `pkg-config` do not reflect the current environment. Minimum sequence: VitaGL library identified → UBO probe passes on Vita →
uniform transport validated → ColorRect/texture/Label → interactive runtime.
Regarding binding, the test in `tools/tests/test_vitagl_ubo_binding.py` serves only
as a check for the presence of the assignment in the source code; it does not replace the probe.

## Limitations

This port does not implement a full GLES3 driver. Shader compilation and
basic probes do not validate every feature of the renderer. Integer attributes,
bitcasts, interpolation, and empty GL functions require specific validation.
3D and GPU particles are outside the scope of the first acceptance milestone.

Historical records of probes and bring-up efforts remain in the Git history.
For current decisions, refer to the evidence matrix and priorities outlined in the ROADMAP.
