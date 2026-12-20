# Using DOMCore from C and C++

Download the [0.7.0 C and C++ SDK](https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz) for Ubuntu 24.04 x86-64. The archive contains headers and a shared library. Both languages call the same C ABI. Choose the C11 functions in `<domcore/dom.h>` or the C++17 classes in `<domcore/dom.hpp>`. Neither needs Python.

From the repository root, with the downloaded archive in this directory and the [runtime libraries](../README.md#build-and-install) installed, run

```sh
tar -xzf domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
cc -std=c11 examples/c/card.c -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o card-c
c++ -std=c++17 examples/cpp/card.cpp -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o card-cpp
./card-c
./card-cpp
```

Both programs print `640px -> 320px`. [C](../examples/c/card.c) checks computed CSS after the edit. [C++](../examples/cpp/card.cpp) measures the new rectangle. These are the native smoke tests. The larger Python test suite covers additional scenarios through the same library.

## Use the C++17 SDK

```cpp
#include <domcore/dom.hpp>
#include <iostream>

int main() {
    domcore::Window window("<article>Hello</article>");
    auto card = window.document.querySelector("article");
    if (!card) return 1;
    card.setTextContent("Hello Leo");
    card.style().setProperty("width", "320px");
    std::cout << card.getBoundingClientRect().width() << '\n';
}
```

Pass wrappers by value. An element keeps the underlying page alive even after the local Window goes out of scope. Compare wrappers with `==` for native object identity. Test for a null match with `if (!card)`. Invalid selectors throw `domcore::DOMException`. A null receiver throws `std::logic_error`.

Web IDL attributes become getters and setters such as `textContent()` and `setTextContent(value)`. Constructors live on the window. Use `window.DOMPoint(10, 20)` or `window.DOMParser().parseFromString(markup, "text/html")`. A detached document has no viewport. For a constructed sheet, call `auto sheet = window.CSSStyleSheet()`, then `sheet.replaceSync(css)` and `window.document.setAdoptedStyleSheets({sheet})`. Query results support `for (auto node : nodes)`. Use `node.asElement()` to check and narrow a node.

## Use the C11 SDK

```c
#include <domcore/dom.h>
#include <stdio.h>

int main(void) {
    DOM_AUTO(Window) window = Window_new("<article>Hello</article>", 1280, 720);
    if (!window) return 1;
    DOM_AUTO(Document) doc = Window_document(window);
    DOM_AUTO(Element) card = Document_querySelector(doc, "article");
    if (!card) return DOM_status ? 1 : 0;
    if (Element_setTextContent(card, "Hello Leo")) return 1;
    DOM_AUTO(String) text = Element_textContent(card);
    if (text.data) puts(text.data);
    return 0;
}
```

The receiver is the first argument. Generated method names use the declaring interface followed by the Web API name. A generated setter returns zero on success. For a generated operation returning an object, inspect `DOM_status` immediately on the calling thread in the same translation unit. A valid selector can return NULL with status zero. Host helpers such as Window_resizeTo and Document_setAdoptedStyleSheets return nonzero on success.

GCC and Clang support `DOM_AUTO(Type)`, which releases one owned value at scope exit, including early returns. Initialize it immediately. Declare the Window first so it is released last. A copied pointer borrows the same value. Never apply automatic cleanup to a borrowed cast such as `Node_asElement(node)`. Keep the original node alive. To retain a reference beyond its scope, acquire another reference with the matching retain function and keep the window alive. Other compilers can use `DOM_Element` and `DOM_drop_Element(&card)` explicitly.

## Coverage and tradeoffs

Both SDKs ship together in the native archive. [One generator](../scripts/generate-native.py) reads the same operation metadata as Python and writes both headers. All 1,852 generated operations have entries. The [shared tests](SUPPORT.md) distinguish compilation, ABI checks and behavior. The hand-written Python helpers have narrower native coverage. In particular, native evaluate currently returns ordered node snapshots. C++ string getters collapse missing and empty values. Use hasAttribute where that distinction matters. C++ rejects cross-window adoption. Some callback signatures, options, arrays and union arguments still use the underlying ABI types. C clients must free compound results with their documented free or clear functions. For observer scheduling use the [host integration guide](HOST.md).

## Low-level ABI for binding authors

1. `dc_window_open` in [domcore.h](../native/domcore.h) creates a headless window with HTML, MIME type, viewport, scale, base URL and media options. Pass the HTML byte count excluding the trailing NUL.
2. `dc_window_document(window)` gives you an owned `margen_document*`. The [generated headers](../native/margen/generated/margen/) expose Web IDL operations such as `margen_document_query_selector`. A successful selector call can return a null match.
3. Read layout directly after edits. Use `dc_window_resize_to` for viewport changes. Use `dc_window_parse` for detached markup or `margen_document_new` for an empty detached XML document. Neither replaces the active document. Follow the [host loop contract](HOST.md) for automatic delivery. The [C observer test](../examples/c/turn.c) verifies two edits share one task.
4. Check status codes and follow [ABI ownership conventions](../native/margen/include/margen/abi.h). Release handles and owned strings before calling `dc_window_close`. Host threads may share retained handles. Wait for all callers before closing a window.

## Build the native SDK

On Ubuntu 24.04 x86-64 install the [build dependencies](../scripts/ubuntu-packages.txt), then run

```sh
scripts/build.sh
scripts/package-native.sh
scripts/test-native.sh dist/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
```

Keep headers and library from the same build. The ABI is experimental.

## Adding another binding

Keep each new adapter in its own directory under `bindings/<language>/` with packaging, examples and integration tests. The existing Python package stays in `sdk/domcore/`. No Python runtime is needed to consume the native SDK.

- Bind the host and generated C headers. Extend shared document behavior in the native layer. Keep conversion, error mapping and resource ownership in the adapter.
- Preserve Web IDL spelling, nullable values, identity and borrowed callback lifetimes. Follow the [ownership rules](OWNERSHIP.md), including retaining borrowed handles before sharing them.
- Test the card example against a packaged SDK, plus invalid selectors, retained nodes and observer delivery. Document exactly which scenarios pass for that binding.
- Leave networking, worker pools and general scheduling to the host language. Focus on HTML and CSS parsing, the live DOM, styles, geometry and document APIs that can run without physical input or browser services.
