# DOMCore for C++

> **Prerelease.** Development of this binding is paused. [Python](python.md) is the supported binding.

[All languages](../README.md#start-with-your-language) · [Examples](../examples/README.md) · [Web APIs](GETTING_STARTED.md)

Measure a card at half the viewport width, edit its title and set a fixed width. The program prints **640px -> 320px**.

## 1. Install and run

Use Ubuntu 24.04 x86-64 with Clang 19 and the C++17 standard library. Download [the 0.7.0 SDK archive](https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz) into an empty directory. The archive includes the example below. Open a terminal in that directory and run

```sh
sudo apt-get install clang-19 g++ libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
tar -xzf domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
clang++-19 -std=c++17 -fdeclspec "$sdk/examples/cpp/card.cpp" \
  -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o card
./card
```

Include `<domcore/dom.hpp>` and keep the same compile and link flags when building your own file. Clang's `-fdeclspec` enables the live attributes used by `card.textContent` and `card.style.width`. GCC does not support this extension. The executable loads libdomcore.so from the SDK's lib directory. Keep it there or update the runtime search path when deploying.

## 2. Read and change the document

```cpp
#include <domcore/dom.hpp>
#include <iostream>

int main()
{
    domcore::Window window(R"(<!doctype html>
        <style>body { margin: 0 } article { width: 50% }</style>
        <article>Hello</article>)");
    auto card = window.document.querySelector("article");
    if (!card) return 1;
    auto before = card.getBoundingClientRect().width;
    card.textContent = "Hello Leo";
    card.style.width = "320px";
    std::cout << before << "px -> " << card.getBoundingClientRect().width << "px\n";
}
```

The Window starts at 1280 × 720 CSS pixels. Its document contains one article. The first measurement reads the border box at 50% width. After the edit the computed width is 320px. The element reference stays live. Read a new rectangle after edits to measure the new layout.

## 3. Handle missing elements and errors

An unmatched selector gives an empty wrapper. Check `if (!card)` before reading it. Invalid selectors throw `domcore::DOMException`. Use hasAttribute to distinguish missing attributes from empty strings. The stylesheet list returned by `adoptedStyleSheets` is a snapshot. Assign a vector back to change it.

## 4. Share work safely

A wrapper keeps the page alive. Pass a copy to a thread and compare wrappers with `==` for object identity. Automatic release happens with the last owner. Avoid mutating the same C++ wrapper variable from two threads. Listener and observer integrations still need host scheduling.

WebCore serializes calls within a process. Independent windows can hold different layouts but share that queue. Use separate processes for simultaneous layout work. Use trusted markup and supply your own resources. DOMCore does not run page scripts or fetch linked stylesheets.

## 5. Try a real document

Use [catalog.html](../examples/fixtures/catalog.html) as standard input for [extract.cpp](../examples/cpp/extract.cpp) to get two article links. Then try [overflow.cpp](../examples/cpp/overflow.cpp) to find the chart that extends beyond a phone viewport. See the [expected output](../examples/README.md).
