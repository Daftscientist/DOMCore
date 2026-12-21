# Python binaries

[Download the 0.8.0a1 Linux wheel and SHA256SUMS](https://github.com/Daftscientist/DOMCore/releases/tag/v0.8.0a1). This is an opt-in alpha. The [stable guide](python.md) covers 0.7.

Use CPython 3.12 on x86-64 Linux with **glibc 2.38 or later**. Check with `getconf GNU_LIBC_VERSION`. In a fresh environment in the download directory, run

```sh
sha256sum -c SHA256SUMS
python -m pip install ./domcore-0.8.0a1-py3-none-manylinux_2_38_x86_64.whl
python -c 'from domcore import Window; print(Window("<p>Hello</p>").document.body.textContent)'
```

Install the fonts your documents use. For a minimal Debian container, start with `apt-get install fontconfig-config fonts-dejavu-core`. Missing fonts or different fallback settings can change line breaks and element sizes.

## What travels with the wheel?

The Linux loader, glibc, libgcc_s, libstdc++ and zlib come from the host. The wheel carries 32 shared libraries required directly or transitively by this engine build, including ICU, GLib, font shaping, image decoding and XML support. Each wheel contains package versions and copyright files in `.dist-info/licenses/linux/`. Test separately if your application loads another GLib stack in the same process.

The wheel passed the Python suite on Ubuntu 24.04 and Debian 13 slim. Its version floor comes from the actual ELF symbols, including those in bundled libraries. Lowering it requires rebuilding against an older runtime and auditing the entire dependency tree again. Alpine's musl needs a separate build.

| Platform | Availability |
| --- | --- |
| Linux glibc x86-64 | Alpha wheel |
| Linux glibc ARM64 | CI build configured, unverified |
| Linux musl x86-64 and ARM64 | No builds yet |
| macOS and Windows x86-64 and ARM64 | Need WebCore platform ports |
| iOS ARM64 and simulator, Android arm64-v8a and x86_64 | Need platform ports and device tests |

## Size and memory

On Ubuntu 24.04 x86-64, the release engine before wheel repair shrank from 41,885,184 to 26,508,976 bytes. Direct shared library dependencies fell from 30 to 21. Some remain transitive dependencies. The compressed portable wheel totals 31,400,433 bytes.

Median process RSS in KiB from five fresh CPython 3.12 processes per build, measured with [footprint.py](../benchmarks/footprint.py). Each window has 100 grid articles and one layout read.

| Build | First window | Ten live windows | After dropping references and collecting |
| --- | ---: | ---: | ---: |
| 0.7 system libraries | 64,672 | 71,392 | 71,492 |
| 0.8 alpha system libraries | 60,312 | 67,000 | 67,100 |
| 0.8 alpha portable | 62,116 | 68,844 | 68,936 |

RSS includes shared mappings. Garbage collection did little to return resident memory to the OS in this test. These numbers measure one workload and do not establish a per-document memory limit.
