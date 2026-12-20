<p align="center"><img src="docs/assets/domcore.svg" width="108" alt=""></p>
<h1 align="center">DOMCore</h1>
<p align="center"><strong>Query HTML, change CSS, and measure the result from Python.</strong></p>
<p align="center">
  <a href="https://github.com/Daftscientist/DOMCore/actions/workflows/ci.yml"><img src="https://github.com/Daftscientist/DOMCore/actions/workflows/ci.yml/badge.svg" alt="Linux build"></a>
  <img src="https://img.shields.io/badge/status-preview-4ed8b2" alt="Preview">
  <a href="LICENSE.md"><img src="https://img.shields.io/badge/license-LGPL--2.1+-8baeff" alt="License"></a>
</p>
<p align="center">
  <a href="#try-the-preview">Build</a> · <a href="docs/SDK.md">Python API</a> · <a href="native/domcore.h">C ABI</a> · <a href="CONTRIBUTING.md">Contribute</a>
</p>

DOMCore brings WebCore’s HTML parser, CSS cascade and layout engine into your process. Give a document a viewport, edit its elements, then read their positions in CSS pixels. Your program controls the document. There’s no browser process or JavaScript engine.

> **Early preview.** The first Linux wheel is awaiting end-to-end verification. No PyPI release is available from this project.

## Measure a card

```python
from domcore import Document

doc = Document("""
    <!doctype html>
    <style>
      body { margin: 0 }
      article { width: 50%; color: navy }
    </style>
    <article>Hello</article>
""", width=1280, height=720)

card = doc.querySelector("article")
print(card.getBoundingClientRect().width)  # 640

card.textContent = "Hello Leo"
card.style.width = "320px"
print(card.getBoundingClientRect().width)  # 320
print(doc.defaultView.getComputedStyle(card).color)
print(card.outerHTML)
```

The same element stays live across edits. Use `DOMParser` when you only need a detached HTML document for queries and serialization.

## Try the preview

The initial target is **Ubuntu 24.04 x86-64 with Python 3.12**. After a successful [CI run](https://github.com/Daftscientist/DOMCore/actions/workflows/ci.yml), download and unzip the wheel artifact. Use a fresh virtual environment with matching system libraries.

```sh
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

The preview lives in [sdk/](sdk/). Running `pip install .` at the repository root still targets the [earlier DOM-only implementation](docs/LEGACY.md). Both packages use the import name `domcore`.

## Scope

| Available in the preview source | Outside the preview |
| --- | --- |
| Selectors, attributes, text and markup | JavaScript and browser automation |
| Inline and computed CSS | Interactive page controls |
| Element geometry and viewport sizing | Screenshots and drawing commands |

The binding covers a subset of the Web APIs. See [API notes and limitations](docs/SDK.md) before using it. Please use trusted markup while the native interface is experimental.

## Contributing

A small HTML example that produces different geometry in WebKit makes an excellent [issue](https://github.com/Daftscientist/DOMCore/issues/new/choose). Include the viewport, fonts and expected result so others can reproduce it.

DOMCore builds on [Margen](https://github.com/Daftscientist/margen) and [WebKit](https://webkit.org/). See [license](LICENSE.md), [notices](NOTICE.md) and [source provenance](docs/PROVENANCE.md).
