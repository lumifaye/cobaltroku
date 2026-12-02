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

### Provision a release runner

The runner is a Linux PC or VM that builds Cobalt; it is **not** your Roku.
`roku-idk` is a label GitHub uses to find that machine. It does not create a
machine or install an SDK. The hosted jobs check release configuration and
upload the ZIP; they do not build the native app.

1. In the repository, go to **Settings → Actions → Runners → New self-hosted
   runner**, select **Linux / x64**, and follow GitHub's setup instructions on
   a dedicated Linux machine. Add the custom label `roku-idk` and use the
   runner only for trusted code. Install the Chromium Linux build dependencies,
   Depot Tools (including its Python bootstrap), and GNU binutils. The runner
   needs access to the servers in `DEPS` and enough RAM and disk for a full
   Cobalt build. `gclient sync` and `runhooks` fetch the pinned sources and
   host toolchains; a Git checkout alone is not enough.
2. Install an authorized Roku SDK with an ARM64 device sysroot and image
   packager. Confirm that its ARM64 sample builds, packages, and installs on
   the intended device. Keep the SDK out of Git. Set these variables in the
   **runner service environment**, not in the repository:

   | Variable | Value |
   | --- | --- |
   | `ROKU_SDK_ROOT` | Absolute SDK directory containing `bin/mksquashfs_roku`. The target toolchains default to `bin/clang`, `bin/clang++`, and `bin/llvm-*` here. Use an SDK-compatible version of Clang that supports this Cobalt revision. |
   | `ROKU_SYSROOT` | Absolute path of the SDK's ARM64 target sysroot, with the target C/C++ ABI and EGL/GLESv2. Both Cobalt and Starboard use it; host build tools do not. |
   | `ROKU_IDK_PACK_ARGS` | JSON array of the arguments to `mksquashfs_roku` from the installed SDK sample recipe. Replace the sample's channel directory and output arguments with `{stage}` and `{image}`, respectively. Omit the executable name. Use the flags and argument order for your SDK; the script never calls generic `mksquashfs`. |
   | `ROKU_IDK_UNSQUASHFS` | Optional path to a compatible `unsquashfs` executable if the runner's default cannot read the SDK's images. It must support `-no-progress -d DEST IMAGE`. |
   | `ROKU_FIRMWARE_LIBS_FILE` | Absolute path to a text file listing ELF library names supplied by the target firmware, one per line. Use the SDK and device documentation. Do not list libraries that are present only on the build machine. |
   | `ROKU_RUNTIME_LIB_DIR` | Absolute directory of any **redistributable ARM64** runtime libraries not supplied by firmware or the Cobalt build. Make each library available under its ELF dependency name (symlinks are fine). If any are packaged, this directory must also contain `runtime-notices.txt`. Do not put SDK system libraries here. |

   For a nonstandard SDK compiler layout, the target toolchains support
   `ROKU_TOOLCHAIN_PREFIX` and the `GN_*_COMPILER` / `GN_*_FLAGS` overrides in
   [`overridable_gcc_toolchain.gni`](../../../starboard/shared/toolchain/overridable_gcc_toolchain.gni).
   Never substitute host libraries or a generic Linux target sysroot.

   The port loads FFmpeg dynamically for AAC/H.264. Supply a compatible
   `libavcodec`/`libavformat`/`libavutil` trio via firmware or the runtime directory
   (for example, `libavcodec.so.61`, `libavformat.so.61`, `libavutil.so.59` for
   FFmpeg 7.1). The release step checks the transitive ELF dependencies of
   bundled libraries too.
3. Start the runner service and check that the `roku-idk` runner shows **Idle**
   in the Runners list. In **Settings → Secrets and variables → Actions →
   Variables**, create the repository variable `ROKU_RELEASE_ENABLED` with
   value `true`. This confirms setup so the preflight can queue the build. If
   the runner goes offline, the build waits for it; setting the variable alone
   cannot produce a release.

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

### Local build on the provisioned host

After running `gclient sync` and the hooks, from the Cobalt checkout:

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