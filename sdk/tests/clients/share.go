package main
import (
    "fmt"
    "runtime"
    "sync"
    "github.com/Daftscientist/DOMCore/go"
)
func must[T any](v T, err error) T { if err != nil {panic(err)};return v }
func main() {
    w:=must(domcore.NewWindow("<main style='width:64px'></main>"))
    doc:=must(w.Document())
    if must(doc.QuerySelector("aside"))!=nil {panic("unexpected match")}
    if _,err:=doc.QuerySelector("[");err==nil {panic("invalid selector accepted")}
    item:=must(doc.QuerySelector("main"))
    var group sync.WaitGroup
    for i:=0;i<6;i++ {
        group.Add(1)
        go func(i int){
            defer group.Done()
            el:=must(doc.QuerySelector("main"))
            if !el.Equal(item){panic("different element")}
            key:=fmt.Sprintf("data-w%d",i)
            for n:=0;n<20;n++ {
                if err:=el.SetAttribute(key,fmt.Sprint(n));err!=nil{panic(err)}
                if must(el.GetAttribute(key))!=fmt.Sprint(n)||must(must(el.GetBoundingClientRect()).Width())!=64 {panic("unexpected value")}
            }
        }(i)
    }
    group.Wait()
    runtime.GC()
    if err:=item.SetTextContent("Hello");err!=nil{panic(err)}
    fmt.Println(must(item.TextContent()),must(item.GetAttribute("data-w5")),must(must(item.GetBoundingClientRect()).Width()))
}
