package main

import (
    "fmt"
    "log"
    "io"
    "os"
    "github.com/Daftscientist/DOMCore/go"
)

func must[T any](v T, err error) T {
    if err != nil { log.Fatal(err) }
    return v
}

func main() {
    html := must(io.ReadAll(os.Stdin))
    window := must(domcore.NewWindow(string(html)))
    doc := must(window.Document())
    links := must(doc.Evaluate("//article/a[@href]"))
    for i,n := uint32(0),must(links.SnapshotLength()); i<n; i++ {
        node := must(links.SnapshotItem(i))
        link := must(node.AsElement())
        fmt.Printf("%s\t%s\n", must(link.TextContent()), must(link.GetAttribute("href")))
    }
}
