<p align="center"><img src="docs/assets/domcore.svg" width="96" alt=""></p>
<h1 align="center">DOMCore</h1>
<p align="center"><strong>Load HTML. Edit the DOM. Measure the layout.</strong></p>
<p align="center">
  <a href="https://github.com/Daftscientist/DOMCore/releases/tag/v0.7.0">Download 0.7.0</a> ·
  <a href="examples/README.md">Examples</a> ·
  <a href="docs/GETTING_STARTED.md">Web APIs</a> ·
  <a href="benchmarks/suite/results.md">Benchmarks</a>
</p>

DOMCore provides the web platform’s document and layout APIs as an embeddable native library, without requiring a browser or JavaScript runtime. It uses WebCore to parse HTML, apply CSS and calculate geometry.

> [!NOTE]
> DOMCore is a proof of concept built on a monolithic WebCore, ahead of the WebCore modularisation work in [Margen](https://github.com/Daftscientist/margen). Margen splits the engine into small crates you link only as needed; DOMCore packages the whole trimmed engine as one library to prove out the APIs, bindings and performance first. Expect the implementation to move onto Margen as that work completes.

## Start with your language

**[Python 3.12](docs/python.md) is the supported binding.** C++, Go, JavaScript, Rust and TypeScript are prerelease. Development on those bindings is paused.

Pick a guide to install DOMCore and measure your first responsive card. The stable release targets **Ubuntu 24.04 on x86-64**. Try the [portable Python alpha](docs/binaries.md) on x86-64 Linux with glibc 2.38 or newer.

| Language | Get started | Try a real document |
| --- | --- | --- |
| C++ (prerelease) | [Clang 19](docs/cpp.md) | [Check overflow](examples/cpp/overflow.cpp) |
| Go (prerelease) | [Go 1.22](docs/go.md) | [Check overflow](examples/go/overflow.go) |
| JavaScript (prerelease) | [Node.js](docs/javascript.md) | [Check overflow](examples/javascript/overflow.js) |
| Python | [Python 3.12](docs/python.md) | [Check overflow](examples/python/overflow.py) |
| Rust (prerelease) | [Cargo](docs/rust.md) | [Check overflow](examples/rust/overflow.rs) |
| TypeScript (prerelease) | [Node.js and TypeScript](docs/typescript.md) | [Check overflow](examples/typescript/overflow.ts) |

## What fits on a phone?

A catalog looks great on desktop. On a 375px screen, a chart with a minimum width of 420px spills over the edge. The [overflow example](examples/README.md) checks three viewport widths and reports the one that fails.

```text
375px: #chart overflows
```

A headless **Window** supplies the viewport. Its **document** gives you the live tree. Select an element, change its styles and read a fresh bounding rectangle. The same reference tracks the element through edits and resizes.

Use DOMCore to check a report before export, test a responsive template in CI or [extract links from markup](examples/README.md). You supply the HTML and CSS. Page scripts never run. DOMCore does not download external resources, drive a UI or paint pixels.

## Before you ship

DOMCore is experimental. Use trusted markup and pin your version. Font availability affects text measurements. Host threads share one engine queue per process. [Explore supported APIs](docs/GETTING_STARTED.md) and check the [tested scenarios](docs/SUPPORT.md) for the parts you rely on.

[Contribute](CONTRIBUTING.md) · [Report a bug](https://github.com/Daftscientist/DOMCore/issues/new/choose) · [Security](SECURITY.md) · [License](LICENSE.md) · [Notices](NOTICE.md)

Built on [Margen](https://github.com/Daftscientist/margen) and [WebKit](https://webkit.org/).
