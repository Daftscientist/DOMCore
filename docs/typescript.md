# DOMCore for TypeScript

> **Prerelease.** Development of this binding is paused. [Python](python.md) is the supported binding.

[All languages](../README.md#start-with-your-language) · [Examples](../examples/README.md) · [Web APIs](GETTING_STARTED.md)

Measure a card at half the viewport width, edit its title and set a fixed width. The program prints **640px -> 320px**.

## 1. Install and run

Use Ubuntu 24.04 x86-64 with Node.js 18 or newer and TypeScript. Download [the 0.7.0 SDK archive](https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz) into an empty directory. The archive includes the example below. Open a terminal in that directory and run

```sh
sudo apt-get install nodejs npm libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
tar -xzf domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
npm install "$sdk/node"
npm install --save-dev typescript@5 @types/node@18
cp "$sdk/examples/typescript/card.ts" .
npx tsc --strict --target es2020 --module commonjs card.ts
node card.js
```

The local package includes both the engine and its type declarations. Keep the extracted directory available when npm links to it. Import Window from domcore so it is distinct from browser globals. Your project can use its own TypeScript configuration after the first run.

## 2. Read and change the document

```ts
import { Window } from "domcore";

const window = new Window(`<!doctype html>
    <style>body{margin:0}article{width:50%}</style>
    <article>Hello</article>`);
const card = window.document.querySelector("article");
if (!card) throw new Error("Missing article");
const before = card.getBoundingClientRect().width;
card.textContent = "Hello Leo";
card.style.width = "320px";
console.log(`${before}px -> ${window.getComputedStyle(card).width}`);
```

The Window starts at 1280 × 720 CSS pixels. Its document contains one article. The first measurement reads the border box at 50% width. After the edit the computed width is 320px. The element reference stays live. Read a new rectangle after edits to measure the new layout.

## 3. Handle missing elements and errors

Strict null checking catches missing matches before property access. Use a guard after querySelector. Invalid selectors throw at runtime. Use the declarations supplied with the package for the exposed subset. This version covers synchronous document operations. Browser event loops and observer callbacks are unavailable in this binding.

## 4. Share work safely

TypeScript uses the Node.js binding. Native references follow JavaScript garbage collection. Live DOM objects stay in the Node environment that created them. Worker messages should carry HTML or plain results. A synchronous layout read occupies the calling JavaScript thread.

WebCore serializes calls within a process. Independent windows can hold different layouts but share that queue. Use separate processes for simultaneous layout work. Use trusted markup and supply your own resources. DOMCore does not run page scripts or fetch linked stylesheets.

## 5. Try a real document

Use [catalog.html](../examples/fixtures/catalog.html) as standard input for [extract.ts](../examples/typescript/extract.ts) to get two article links. Then try [overflow.ts](../examples/typescript/overflow.ts) to find the chart that extends beyond a phone viewport. See the [expected output](../examples/README.md).
