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

## ARM64 sideload releases

The [Roku ARM64 release workflow](../../../.github/workflows/roku-release.yaml)
builds `//cobalt:cobalt` from the selected commit and publishes
`cobalt-roku-arm64.zip` on GitHub Releases. The ZIP contains the
SDK-generated `cobalt-roku-arm64.squashfs.bin` and [installation instructions](release/INSTALL.md).
It is not a regular BrightScript ZIP. Roku deprecated the public IDK, and only
compatible devices and firmware can install native ARM64 IDK apps.

### Configure GitHub-hosted releases

All release jobs run on GitHub-hosted Ubuntu. You do **not** need to register
or leave a PC or VM running. GitHub's image does not include Roku's SDK, so the
build downloads it from private storage at run time. Use only an authorized
SDK you are permitted to use in CI. Keep the SDK out of Git and GitHub Releases.

1. Prepare a `.tar.gz` bundle with this layout at the archive root:

   ```text
   sdk/                  # SDK tree with bin/mksquashfs_roku and host toolchain
   sysroot/              # Roku ARM64 target headers and libraries
   pack-args.json        # mksquashfs_roku argument array from the SDK sample
   firmware-libs.txt     # one firmware-provided ELF library name per line
   runtime/              # optional: redistributable ARM64 shared libraries
   ```

   - `sdk/bin/` must contain executable `mksquashfs_roku`, `clang`, `clang++`,
     `llvm-ar`, `llvm-readelf`, and `llvm-nm`. Use SDK-compatible Clang that
     supports this Cobalt revision. Wrappers or relative symlinks within the
     archive are fine. Include a compatible `sdk/bin/unsquashfs` if the
     standard Ubuntu unpacker cannot read the SDK's images.
   - In `pack-args.json`, use the SDK sample's argument order and flags. Replace
     its input directory and output image arguments with `{stage}` and
     `{image}` (one of each). Do not include the packer executable name.
   - List only libraries provided by the device firmware in `firmware-libs.txt`.
     Supply any other runtime libraries under their ELF dependency names in
     `runtime/`, with `runtime-notices.txt` if they are redistributed. The port
     loads FFmpeg dynamically for AAC/H.264, so it needs a matched
     `libavcodec`/`libavformat`/`libavutil` set either in firmware or `runtime/`.
     Do not bundle SDK system libraries for redistribution.

2. Upload the archive to access-controlled storage. Under **Settings → Secrets
   and variables → Actions**, set:

   | Type | Name | Value |
   | --- | --- | --- |
   | Secret | `ROKU_SDK_URL` | Private HTTPS download URL (for example, a signed URL that is still valid when the job starts). |
   | Variable | `ROKU_SDK_SHA256` | The SHA-256 digest from `sha256sum` for that exact archive. |

   Do not post the URL or SDK in chat, issues, or the repository. The workflow
   verifies the digest before extraction, and never caches or uploads the SDK.
   `ROKU_RELEASE_ENABLED` is no longer needed. If the URL or digest is missing,
   preflight fails before checking out or building Cobalt.

3. If the standard `ubuntu-24.04` runner runs out of disk, memory, or time,
   use the optional Actions variable `ROKU_HOSTED_BUILD_RUNNER` to select a
   **larger GitHub-hosted Ubuntu x64** runner, if available on your plan. The job
   will reject a self-hosted runner. The workflow installs the host build
   dependencies and pinned Depot Tools, then syncs the pinned Cobalt sources
   and runs the build hooks automatically.

### Publish

- **Tag:** Push a `vX.Y.Z` tag (optionally with a suffix like `-rc.1`) on a commit
  containing this workflow.
- **Branch:** Push a commit with the subject `Roku-Release: v0.1.0`. To request
  a release without changing any files, use
  `git commit --allow-empty -m 'Roku-Release: v0.1.0'` before pushing.
  This works even if the workflow isn't on the default branch. Ordinary branch
  pushes skip the release jobs.
- **Manual:** When the workflow is available in the Actions tab, choose
  **Roku ARM64 release**, select the ref, and enter the release tag.

Branch and manual runs create a missing tag only after a successful build. An
existing tag must point at the selected commit, and releases are not overwritten.

Packaging validates the executable, Starboard, the runtime library closure,
resource pack, fonts, certificate set, manifest, launcher, and images. It then
extracts the SDK's image and verifies that all staged files survived packaging.
Only that ZIP is passed to the publishing job. These checks are not a substitute
for launching the app on the intended device.

### Optional local build for debugging

For local development only, install the SDK with the toolchain described above
and set `ROKU_SDK_ROOT`, `ROKU_SYSROOT`, `ROKU_IDK_PACK_ARGS`, and
`ROKU_FIRMWARE_LIBS_FILE`. Set `ROKU_RUNTIME_LIB_DIR` and
`ROKU_IDK_UNSQUASHFS` if needed. After running `gclient sync` and the hooks,
from the Cobalt checkout:

```sh
python3 third_party/starboard/roku/release/package.py check-sdk
python3 cobalt/build/gn.py --no-rbe --no-check -p roku-arm64 -c gold \
  --root-target=//cobalt:cobalt
ninja -C out/roku-arm64_gold cobalt:cobalt
python3 third_party/starboard/roku/release/package.py package \
  --build-dir out/roku-arm64_gold --tag v0.1.0 \
  --output out/cobalt-roku-arm64.zip
```

`roku-arm` remains a registered build platform, but the release workflow does
not publish ARMv7 images.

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

This port uses the shared POSIX/Starboard implementations. Validate builds
with NPLB, Starboard unit tests, and on-device testing in the Roku SDK
environment before relying on them.