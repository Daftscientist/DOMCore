<p align="center"><img src="docs/assets/domcore.svg" width="108" alt=""></p>
<h1 align="center">DOMCore</h1>
<p align="center"><strong>Find out what fits before you ship the HTML.</strong></p>
<p align="center">
  <a href="https://github.com/Daftscientist/DOMCore/releases"><img src="https://img.shields.io/badge/download-v0.7.0-4ed8b2" alt="Download 0.7.0"></a>
  <img src="https://img.shields.io/badge/Python-3.12-8baeff" alt="Python 3.12">
  <a href="LICENSE.md"><img src="https://img.shields.io/badge/license-LGPL--2.1+-8baeff" alt="License"></a>
</p>
<p align="center">
  <a href="#build-and-install">Build</a> · <a href="docs/SDK.md">Python API</a> · <a href="docs/NATIVE.md">C and C++</a> · <a href="CONTRIBUTING.md">Contribute</a>
</p>

DOMCore provides the web platform's document and layout APIs as an embeddable native library, without requiring a browser or JavaScript runtime.

[Get started](docs/GETTING_STARTED.md) · [Run the examples](examples/README.md) · [Compare performance](benchmarks/suite/results.md)

A headless Window owns a viewport and one active document. WebCore parses the HTML, applies CSS and computes layout. Create independent windows to compare the same markup at different sizes.

Catch a chart that spills off a phone screen, extract links from a catalog or check how a CSS change affects a card. The same native engine handles all three tasks in Python, C and C++.

| Try it | Python | C11 | C++17 |
| --- | --- | --- | --- |
| Check overflow at three widths | [Python](examples/python/overflow.py) | [C](examples/c/overflow.c) | [C++](examples/cpp/overflow.cpp) |
| Extract article links with XPath | [Python](examples/python/extract.py) | [C](examples/c/extract.c) | [C++](examples/cpp/extract.cpp) |

[Explore the interfaces](docs/INTERFACES.md) or read about [ownership and threading](docs/OWNERSHIP.md).

[Measured performance](benchmarks/suite/README.md) · [Tested behaviors](docs/SUPPORT.md) · [Host integration](docs/HOST.md)

## Language support

All three languages have Web API bindings generated from the same interface definitions. They share one WebCore engine. The Python wheel bundles the engine. The C and C++ bindings ship together with the same shared library.

| Language | Web API bindings | Download | Example |
| --- | --- | --- | --- |
| Python | [Python objects](docs/SDK.md) | [Wheel][wheel] | [Card](examples/python/card.py) |
| C11 | [C functions](docs/NATIVE.md#use-the-c11-sdk) | [C/C++ SDK][native] | [Card](examples/c/card.c) |
| C++17 | [C++ classes](docs/NATIVE.md#use-the-c17-sdk) | [C/C++ SDK][native] | [Card](examples/cpp/card.cpp) |

[wheel]: https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-py3-none-linux_x86_64.whl
[native]: https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz

[Language differences](docs/NATIVE.md#coverage-and-tradeoffs) · [Tested behavior](docs/SUPPORT.md)

TypeScript, Rust and Go bindings are deferred. See [how to add a binding](docs/NATIVE.md#adding-another-binding).

### One document, three bindings

Each SDK uses a Window to load markup and gives you a live document. These snippets assume a matching article and a valid window.

```python
card = window.document.querySelector("article")
card.textContent = "Hello Leo"
```

```cpp
auto card = window.document.querySelector("article");
card.setTextContent("Hello Leo");
```

```c
DOM_AUTO(Document) doc = Window_document(window);
DOM_AUTO(Element) card = Document_querySelector(doc, "article");
Element_setTextContent(card, "Hello Leo");
```

## Measure a card

```python
from domcore import Window

window = Window("""
    <!doctype html>
    <style>
      body { margin: 0 }
      article { width: 50%; color: navy }
    </style>
    <article>Hello</article>
""", width=1280, height=720)

doc = window.document
card = doc.querySelector("article")
print(card.getBoundingClientRect().width)  # 640

card.textContent = "Hello Leo"
card.style.width = "320px"
print(card.getBoundingClientRect().width)  # 320
print(window.getComputedStyle(card).color)
print(card.outerHTML)
```

The same element stays live across edits. Resize the document with `window.resizeTo(640, 480)`. Python delivers observer callbacks automatically, using asyncio when available. Use `window.DOMParser()` when you only need a detached HTML document for queries and serialization.

## Build and install

For C or C++, follow the [native SDK instructions](docs/NATIVE.md). No Python installation is required to use the shared library.

Download the [Python wheel](https://github.com/Daftscientist/DOMCore/releases/tag/v0.7.0) for **Ubuntu 24.04 x86-64**. We test with Python 3.12. Install from the download directory in a fresh environment.

```sh
sudo apt-get install python3-venv libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
python3 -m venv .venv
source .venv/bin/activate
python -m pip install ./domcore-*.whl
```

<details>
<summary><strong>Build the wheel from source</strong></summary>

From the repository root, in a Python virtual environment, run

```sh
sudo apt-get update
sudo apt-get install -y $(cat scripts/ubuntu-packages.txt)
python -m pip install build pytest
./scripts/build-sdk.sh
python -m pip install dist/domcore-*.whl
python -m pytest sdk/tests
```

The first build compiles WebCore and Skia. Allow several hours on a small machine. Set `CMAKE_BUILD_PARALLEL_LEVEL` to tune concurrency. The default is two jobs.

</details>

Running `pip install .` builds the WebCore package. The [earlier prototype](legacy/) is archived separately.

## Scope

| Document features | Outside DOMCore |
| --- | --- |
| HTML and CSS parsing | Fetch, networking and Web Workers |
| Selectors, attributes, text and markup | JavaScript and browser automation |
| Inline and computed CSS | OS input and physical drag sessions |
| Element geometry and viewport sizing | Screenshots and drawing commands |
| Selection, observers and animation timing | Autonomous browser event loops |

See [tested behaviors and known gaps](docs/SUPPORT.md) for the 0.7.0 wheel. See [API notes and limitations](docs/SDK.md) before using it. Please use trusted markup while the native interface is experimental.

## Contributing

A small HTML example that produces different geometry in WebKit makes an excellent [issue](https://github.com/Daftscientist/DOMCore/issues/new/choose). Include the viewport, fonts and expected result so others can reproduce it.

DOMCore builds on [Margen](https://github.com/Daftscientist/margen) and [WebKit](https://webkit.org/). See [license](LICENSE.md), [notices](NOTICE.md) and [source provenance](docs/PROVENANCE.md).
