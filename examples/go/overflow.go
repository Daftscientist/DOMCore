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
    articles := must(doc.QuerySelectorAll("article"))
    for _, width := range []int32{375,768,1280} {
        if err := window.ResizeTo(width,720); err!=nil {log.Fatal(err)}
        for i,n := uint32(0),must(articles.Length()); i<n; i++ {
            node := must(articles.Item(i))
            article := must(node.AsElement())
            box := must(article.GetBoundingClientRect())
            if must(box.Left()) < 0 || must(box.Right()) > float64(width) {
                fmt.Printf("%dpx: #%s overflows\n",width,must(article.Id()))
            }
        }
    }
}
