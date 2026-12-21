# DOMCore for Go

> **Prerelease.** Development of this binding is paused. [Python](python.md) is the supported binding.

[All languages](../README.md#start-with-your-language) · [Examples](../examples/README.md) · [Web APIs](GETTING_STARTED.md)

Measure a card at half the viewport width, edit its title and set a fixed width. The program prints **640px -> 320px**.

## 1. Install and run

Use Ubuntu 24.04 x86-64 with Go 1.22 and cgo enabled. Download [the 0.7.0 SDK archive](https://github.com/Daftscientist/DOMCore/releases/download/v0.7.0/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz) into an empty directory. The archive includes the example below. Open a terminal in that directory and run

```sh
sudo apt-get install golang-go gcc libicu74 libxml2 libepoxy0 liblcms2-2 libwebpdemux2 libharfbuzz-icu0 libjpeg-turbo8 libcairo2 libfontconfig1 libtasn1-6 libatomic1 fonts-dejavu-core
tar -xzf domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
go mod init example.org/card
go mod edit -replace github.com/Daftscientist/DOMCore/go="$sdk/go"
go mod edit -require github.com/Daftscientist/DOMCore/go@v0.0.0
export LD_LIBRARY_PATH="$sdk/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
go run "$sdk/examples/go/card.go"
```

The local module replacement points at your downloaded package. In an existing module skip go mod init. Keep the SDK path available when running the executable. To start editing, copy card.go into your project. The example's must helper exits on errors. In a service, return those errors to your caller.

## 2. Read and change the document

```go
package main

import (
    "fmt"
    "log"
    "github.com/Daftscientist/DOMCore/go"
)

func must[T any](v T, err error) T {
    if err != nil { log.Fatal(err) }
    return v
}

func main() {
    window := must(domcore.NewWindow(`<!doctype html>
        <style>body{margin:0}article{width:50%}</style>
        <article>Hello</article>`))
    doc := must(window.Document())
    card := must(doc.QuerySelector("article"))
    if card == nil { log.Fatal("Missing article") }
    before := must(must(card.GetBoundingClientRect()).Width())
    if err := card.SetTextContent("Hello Leo"); err != nil { log.Fatal(err) }
    style := must(card.Style())
    if err := style.SetProperty("width","320px"); err != nil { log.Fatal(err) }
    after := must(must(window.GetComputedStyle(card)).GetPropertyValue("width"))
    fmt.Printf("%gpx -> %s\n",before,after)
}
```

The Window starts at 1280 × 720 CSS pixels. Its document contains one article. The first measurement reads the border box at 50% width. After the edit the computed width is 320px. The element reference stays live. Read a new rectangle after edits to measure the new layout.

## 3. Handle missing elements and errors

Go exports identifiers with capital letters. Call `window.Document()` to access the active document and `card.SetTextContent("Hello Leo")` to write a live attribute. A valid query with no match returns nil and no error. Check the error first. Use `Equal` to compare DOM identity.

## 4. Share work safely

Pass the same element to goroutines. The Go runtime keeps the native object alive through calls and schedules release after collection. You do not need to lock an OS thread. Treat a read followed by a write as two operations and synchronize the pair if order matters.

WebCore serializes calls within a process. Independent windows can hold different layouts but share that queue. Use separate processes for simultaneous layout work. Use trusted markup and supply your own resources. DOMCore does not run page scripts or fetch linked stylesheets.

## 5. Try a real document

Use [catalog.html](../examples/fixtures/catalog.html) as standard input for [extract.go](../examples/go/extract.go) to get two article links. Then try [overflow.go](../examples/go/overflow.go) to find the chart that extends beyond a phone viewport. See the [expected output](../examples/README.md).
