# DOMCore for Python

[Python execution, callback timing and API gaps](python-runtime.md)

[All languages](../README.md#start-with-your-language) · [Examples](../examples/README.md) · [Web APIs](GETTING_STARTED.md)

Measure a card at half the viewport width, edit its title and set a fixed width. The program prints **640px -> 320px**.

## 1. Install and run

Use Ubuntu 24.04 x86-64 with Python 3.12. Download the **Python wheel** from [DOMCore 0.7.0](https://github.com/Daftscientist/DOMCore/releases/tag/v0.7.0) into an empty directory. Save the code in step 2 as card.py there. Open a terminal in that directory and run

```sh
sudo apt-get install python3-venv libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
python3 -m venv .venv
source .venv/bin/activate
python -m pip install ./domcore-0.7.0-*.whl
python card.py
```

Keep the virtual environment active for the other examples. The wheel includes the engine. There is no browser driver to install.

## 2. Read and change the document

```py
from domcore import Window

window = Window("<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>")
card = window.document.querySelector("article")
before = card.getBoundingClientRect().width
card.textContent = "Hello Leo"
card.style.width = "320px"
print(f"{before:g}px -> {window.getComputedStyle(card).width}")
```

The Window starts at 1280 × 720 CSS pixels. Its document contains one article. The first measurement reads the border box at 50% width. After the edit the computed width is 320px. The element reference stays live. Read a new rectangle after edits to measure the new layout.

## 3. Handle missing elements and errors

A valid selector with no match returns None. Invalid selectors raise DOMException. The Window creates an active document. `window.DOMParser().parseFromString(html, "text/html")` makes a detached document for parsing without layout. See the [Python API guide](SDK.md) for stylesheets and observers.

## 4. Share work safely

Pass ordinary objects to Python threads. References keep their document alive, and Python handles cleanup. In a script, observer callbacks normally run before the edit returns. With asyncio, delivery can be scheduled for the next loop turn. The callback itself runs on the engine thread. To update an asyncio object, use loop.call_soon_threadsafe. Never wait inside a callback for another thread making a DOM call.

WebCore serializes calls within a process. Independent windows can hold different layouts but share that queue. Use separate processes for simultaneous layout work. Use trusted markup and supply your own resources. DOMCore does not run page scripts or fetch linked stylesheets.

## 5. Try a real document

Use [catalog.html](../examples/fixtures/catalog.html) as standard input for [extract.py](../examples/python/extract.py) to get two article links. Then try [overflow.py](../examples/python/overflow.py) to find the chart that extends beyond a phone viewport. See the [expected output](../examples/README.md).
