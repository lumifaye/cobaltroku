# Install Cobalt on a Roku development device

This is an **experimental ARM64 native Roku IDK build**, not a Roku Channel
Store app or a regular BrightScript ZIP. You need a device **and firmware**
that accept ARM64 native IDK images (`roIDK`). Roku deprecated the public IDK;
developer mode alone does not guarantee native app support.

1. Extract `cobalt-roku-arm64.zip`. Do not unpack, rename, or re-zip the
   `cobalt-roku-arm64.squashfs.bin` inside it.
2. Enable developer mode on the Roku using [Roku's developer setup guide](https://developer.roku.com/dev/docs/developer-setup).
3. From a computer on the same network, open the Roku's IP address in a browser
   and sign in to the **Development Application Installer** (`rokudev` and the
   password you set on the device).
4. Upload **`cobalt-roku-arm64.squashfs.bin`**, then select **Install** (or
   **Replace**). The outer ZIP is for download only. This replaces any app
   currently sideloaded in the development slot.

If the installer rejects the native image, check IDK and ARM64 userspace
support for your model and firmware. Developer mode on an unsupported device
cannot run this build. Playback, DRM, and remote input are not certified.
