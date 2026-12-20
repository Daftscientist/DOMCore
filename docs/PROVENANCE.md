# Source provenance

DOMCore started from the monolithic Margen source tree at commit
`a4f3408ae1c4c9aeed3672919ff0c986509b5a4a` (2026-11-25).
The initial import preserved the `webkit/` subtree. The SDK updates Source/Margen to expose the live document internally, build a shared library and omit the embedding paint and snapshot methods.

The original upstream base was WebKitGTK 2.54.3:

- Source: https://webkitgtk.org/releases/webkitgtk-2.54.3.tar.xz
- SHA-256 recorded by the original project: `2779c1b46f88762e8400650271ba14452dc4e30b37059981552d8b562b7d0862`
- Original pristine import commit: `5e046b35bdb1ee614a8cda69fa45aa0fc00f21c5`

[UPSTREAM-CHANGES.tsv](UPSTREAM-CHANGES.tsv) records the file-level modifications (M), additions (A) and deletions (D) relative to that pristine import, with rename detection disabled. The original upstream tarball and private development history are not bundled in this repository.

The manifest is a starting point for auditing changes; it is not a substitute for any legally required source modification notices or third-party licence attribution. See [LICENSING.md](LICENSING.md) for the remaining work before distribution.

The Web IDL bridge is imported from [Margen ea5834e](https://github.com/Daftscientist/margen/tree/ea5834e8ed71496080ecaf7936ca3ee7a6171003/crates). DOMCore adds the animation timing include to the generated C++ and generates the Python metadata with `scripts/generate-bindings.py`. The WebCore KeyframeEffect source and header expose a native keyframe input method that delegates offset interpolation to WebCore.

The Python wheel installs a replaceable `domcore/libdomcore.so`. Check out the source revision of the wheel, build with `scripts/build.sh`, then replace that file with `build/profile-core/sdk/libdomcore.so` before importing the module in a new process. Keep the matching ABI metadata with the library.

The 0.6 SDK generates native dispatch wrappers from the C headers. The engine thread owns WebCore execution. XPath uses libxml2 over a mirror built from the native DOM. The Python, C and C++ clients use the same shared library.

In 0.7, DOMCore changed WTF's ThreadingPOSIX.cpp to delay signal handler installation until a thread suspension request, so loading a document leaves host signal handlers intact.
