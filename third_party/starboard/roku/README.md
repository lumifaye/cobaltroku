# Roku Starboard Port

This directory contains an original Starboard port for Roku OS devices.

The historical public Cobalt/Roku port is not available in the upstream
repository. This implementation follows the current Cobalt Starboard porting
contract and is intended to be completed and validated inside the Roku native
sdk/NDK environment.

## Layout

```
third_party/starboard/roku/
  shared/                    Code shared by Roku binary variants
    platform_configuration/  Shared compiler and platform configuration
    media/                   Codec support and media capability queries
    player/                  Software player component factory
    audio/                   Audio sink implementation
    drm/                     DRM interface (platform-backed integration point)
    input/                   Roku remote/input mapping
  arm/                       ARMv7 hard-float binary variant
  arm64/                     ARMv8/AArch64 binary variant
```

Each binary variant supplies `configuration_public.h`, `args.gn`,
`platform_configuration/BUILD.gn`, `platform_configuration/configuration.gni`,
`toolchain/BUILD.gn`, and `BUILD.gn`.

## Build

Register platforms in `starboard/build/platforms.py`:

```
'roku-arm': 'third_party/starboard/roku/arm',
'roku-arm64': 'third_party/starboard/roku/arm64',
```

Then generate a build with:

```
python3 cobalt/build/gn.py -c debug -p roku-arm
ninja -C out/roku-arm_debug nplb
```

The default toolchain uses the Roku SDK's Clang toolchain. Set `ROKU_SDK_ROOT`
to the SDK installation and, when necessary, provide `ROKU_TOOLCHAIN_PREFIX`,
`ROKU_SYSROOT`, and the `GN_*_COMPILER` / `GN_*_FLAGS` overrides used by
`overridable_gcc_toolchain.gni`.

## Assumptions and open integration items

The following items are intentionally explicit because the Roku SDK, device
architecture, graphics stack, media pipeline, DRM system, audio device, and
input event source were not provided with the initial port request:

- The port targets Roku OS on ARMv7-A hard-float and ARMv8-A/AArch64 Linux-like
  userspace.
- POSIX APIs (pthread, socket, mmap, filesystem, locale, time, signals) are
  assumed to be available through the Roku SDK.
- EGL 1.4 and GLES2 are assumed. `gl_type = "system_gles2"` by default. If the
  SDK uses a different graphics stack, replace `system_egl.cc`/`system_gles2.cc`
  and update `gl_type`.
- The reference player factory uses software decoding (FFmpeg, FDK-AAC, Opus,
  libvpx, dav1d, libde265, OpenH264) with GLES decode-to-texture and punch-out
  video. Production Roku builds should replace these with Roku hardware
  decoder/compositor components and an audio sink backed by the Roku audio
  service.
- DRM uses the Starboard stub in the public tree. A production implementation
  must provide `SbDrmCreateSystem` and `MediaIsKeySystemSupported` for the
  Roku-supported key systems (for example Widevine or PlayReady).
- Input assumes Linux input-event-compatible remote/keyboard events. Roku
  native input callbacks should be adapted to `SbInputData`/`SbKey` in
  `input/key_map.cc` or through the Roku event queue.
- System properties and paths use environment overrides plus generic Roku
  defaults. They should be wired to Roku device-info, advertising, and
  certification APIs for production certification.
- The main/event loop uses `starboard::QueueApplication` driven by a
  poll/condition-variable event wait. It can be replaced with the Roku native
  application lifecycle and input callback loop without changing Starboard.

## Validation

This port is structurally complete and uses the shared POSIX/Starboard
implementations. It should be validated with NPLB, Starboard unit tests, and
on-device testing in the Roku SDK environment. A local GN/Ninja/Clang build
was not possible in this checkout because those tools are not installed.