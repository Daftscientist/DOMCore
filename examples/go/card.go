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
