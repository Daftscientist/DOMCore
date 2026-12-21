# Examples

**Python is the supported binding.** All other language bindings are prerelease and paused.

All six languages use the same markup and expected results. Start with your language guide for the installation commands.

| Guide | Measure a card | Extract links | Check overflow |
| --- | --- | --- | --- |
| [C++](../docs/cpp.md) | [card.cpp](cpp/card.cpp) | [extract.cpp](cpp/extract.cpp) | [overflow.cpp](cpp/overflow.cpp) |
| [Go](../docs/go.md) | [card.go](go/card.go) | [extract.go](go/extract.go) | [overflow.go](go/overflow.go) |
| [JavaScript](../docs/javascript.md) | [card.js](javascript/card.js) | [extract.js](javascript/extract.js) | [overflow.js](javascript/overflow.js) |
| [TypeScript](../docs/typescript.md) | [card.ts](typescript/card.ts) | [extract.ts](typescript/extract.ts) | [overflow.ts](typescript/overflow.ts) |
| [Python](../docs/python.md) | [card.py](python/card.py) | [extract.py](python/extract.py) | [overflow.py](python/overflow.py) |
| [Rust](../docs/rust.md) | [card.rs](rust/card.rs) | [extract.rs](rust/extract.rs) | [overflow.rs](rust/overflow.rs) |

## Measure a card

The example includes its own HTML. Each language prints `640px -> 320px`.

## Extract catalog links

Use [catalog.html](fixtures/catalog.html) as standard input. The XPath expression selects article links and skips the navigation bar. The output contains tab-separated titles and relative links.

```text
Atlas	/atlas
Café guide	/cafe
```

## Check responsive overflow

Pass the same catalog on standard input. The example keeps the article references while resizing to 375, 768 and 1280 CSS pixels. Only the smallest viewport clips a chart.

```text
375px: #chart overflows
```

Change the chart's minimum width in the fixture from 420px to 320px and run it again. No article should extend beyond the viewport.
