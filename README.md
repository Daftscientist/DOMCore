# DOMCore

**HTML and CSS as a native document engine.**

DOMCore is an embeddable C++ engine derived from WebCore, the rendering engine in WebKit. It provides HTML parsing, CSS style resolution, layout, structured document snapshots and optional raster output, without embedding a browser interface or an executing JavaScript engine.

The host owns application logic, resource loading and platform integration. DOMCore owns the document and its presentation.

## What it does

- Parse HTML, XHTML and SVG and resolve CSS using WebCore.
- Perform layout for a specified viewport and device pixel ratio.
- Export a structured snapshot (JSON or FlatBuffers) containing document, layout, style and fragment data, without painting pixels.
- Render a document to an RGBA bitmap or PNG using Skia in the full profile.
- Handle pointer, keyboard and text input, focus, selection and scrolling in the full profile.
- Let the host supply assets and handle navigation, clipboard operations and native picker requests.

The engine does not execute JavaScript or fetch resources from the network. A general-purpose DOM mutation API, language bindings, display-list export, SVG/PDF export and broader platform portability are not delivered by this initial import.

## Status

Early development. DOMCore begins with the original monolithic Margen engine (November 2026), before its Rust crate decomposition. The current baseline was developed on Ubuntu 24.04 x86-64; other platforms and architectures are not yet verified. It still uses the native dependencies of that WebCore port, including GLib, Skia and the font stack.

No release has been published yet. The legacy Margen identifiers in the C++ API, build system and CLI tools are retained for compatibility.

## Build from source

The existing manual Linux build scripts are included. Install the dependencies listed in [the development notes](docs/PROJECT.md#22-what-was-set-up-2026-11-19), including a recent Clang/LLD toolchain, CMake, Ninja, Ruby, Python, and the required graphics and font libraries. The preflight script lists missing required tools, libraries and fonts.

```sh
git clone https://github.com/Daftscientist/DOMCore.git
cd DOMCore
scripts/preflight.sh
scripts/configure.sh
scripts/build.sh
```

The default full profile includes painting and interaction. For a smaller snapshot-oriented build:

```sh
scripts/configure.sh --profile core
BUILD_DIR="$PWD/build/profile-core" scripts/build.sh
```

This is a source build, not an installation package. The core profile omits the interactive viewer, GPU code and image encoders; it is not yet a dependency-free port.

## Try it

After building the full profile, the tools are under `build/htmlcss/bin/`.

```sh
# Layout and structured document data only; no screenshot
build/htmlcss/bin/margen_snapshot --size 800x600 --format json tests/samples/hello.html > layout.json

# Binary FlatBuffers snapshot
build/htmlcss/bin/margen_snapshot --format bin tests/samples/hello.html > layout.bin

# Raster output
build/htmlcss/bin/margen_render --size 800x600 tests/samples/hello.html output.png

# Interactive SDL2 viewer
build/htmlcss/bin/margen-view tests/samples/interactive.html
```

The core profile's snapshot tool is under `build/profile-core/bin/`.

## Embedding

The C++ public header is [margen.h](webkit/Source/Margen/include/margen/margen.h). Create an engine and a page, load HTML with a base URL, and lay it out. Consumers can take a snapshot directly or opt into painting.

```cpp
auto engine = Margen::Engine::create();
auto page = engine->createPage("main", 800, 600);
page->loadHTML("<h1>Hello, DOMCore!</h1>", "file:///index.html");
page->layout();

auto json = page->snapshotJSON(Margen::SnapshotOptions{});
```

See the [embedding API](docs/API-PHASE1.md) and [snapshot schema](docs/SNAPSHOT-SCHEMA.md) for ownership, resource providers, options and the host interface.

## Project layout

| Directory | Contents |
| --- | --- |
| `webkit/Source/Margen/` | Embedding API, tools, host integration and snapshot implementation |
| `webkit/Source/WebCore/` | HTML/CSS, DOM and layout implementation |
| `webkit/Source/WTF/` | WebKit foundation utilities |
| `scripts/` | Existing local build and test tools |
| `tests/` | Samples, regression tests and reference-test baselines |
| `docs/` | Architecture and historical development notes |

## Contributing and licensing

See [CONTRIBUTING.md](CONTRIBUTING.md), [source provenance](docs/PROVENANCE.md), [licensing](LICENSE.md) and [third-party attribution](NOTICE.md). The original project code is LGPL-2.1-or-later; WebKit-derived files retain their respective licences. A licensing review and release checklist remain outstanding before public distribution.

DOMCore is not affiliated with or endorsed by Apple or the WebKit project.
