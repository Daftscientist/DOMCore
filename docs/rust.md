# DOMCore for Rust

> **Prerelease.** Development of this binding is paused. [Python](python.md) is the supported binding.

[All languages](../README.md#start-with-your-language) · [Examples](../examples/README.md) · [Web APIs](GETTING_STARTED.md)

Measure a card at half the viewport width, edit its title and set a fixed width. The program prints **640px -> 320px**.

## 1. Install and run

Use Ubuntu 24.04 x86-64 with Rust 1.75 or newer and Cargo. Download [the 0.7.0 SDK archive](https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz) into an empty directory. The archive includes the example below. Open a terminal in that directory and run

```sh
sudo apt-get install cargo gcc libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
tar -xzf domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
cargo new --bin card
cd card
cargo add --path "$sdk/rust"
cp "$sdk/examples/rust/card.rs" src/main.rs
export LD_LIBRARY_PATH="$sdk/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cargo run
```

Cargo uses the package from the extracted directory. Keep the SDK's library directory available when deploying. Your first program is now in src/main.rs. For an existing project use cargo add from its root and keep your existing main function.

## 2. Read and change the document

```rs
use domcore::Window;

fn main() -> Result<(), String> {
    let window = Window::new("<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>")?;
    let card = window.document()?.query_selector("article")?.ok_or("Missing article")?;
    let before = card.get_bounding_client_rect()?.width()?;
    card.set_text_content("Hello Leo")?;
    card.style()?.set_property("width", "320px")?;
    let after = window.get_computed_style(&card)?.get_property_value("width")?;
    println!("{before}px -> {after}");
    Ok(())
}
```

The Window starts at 1280 × 720 CSS pixels. Its document contains one article. The first measurement reads the border box at 50% width. After the edit the computed width is 320px. The element reference stays live. Read a new rectangle after edits to measure the new layout.

## 3. Handle missing elements and errors

Methods use snake_case. Read attributes through `card.text_content()?` and write through `card.set_text_content("Hello Leo")?`. A selector returns a Result containing an Option. An invalid selector is an error. A valid selector with no match gives Ok(None).

## 4. Share work safely

Clone a wrapper to retain the same DOM object. It can move into a Rust thread. The last owner releases the handle automatically. Compare wrappers with == for DOM identity. Synchronize compound operations in the application when order matters.

WebCore serializes calls within a process. Independent windows can hold different layouts but share that queue. Use separate processes for simultaneous layout work. Use trusted markup and supply your own resources. DOMCore does not run page scripts or fetch linked stylesheets.

## 5. Try a real document

Use [catalog.html](../examples/fixtures/catalog.html) as standard input for [extract.rs](../examples/rust/extract.rs) to get two article links. Then try [overflow.rs](../examples/rust/overflow.rs) to find the chart that extends beyond a phone viewport. See the [expected output](../examples/README.md).
