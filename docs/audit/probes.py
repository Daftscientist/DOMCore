from domcore import Document, DOMParser, MutationObserver
import domcore
a = Document('<!doctype html><main style="width:50%;float:left">Test</main>', width=800)
b = Document('<!doctype html><p>Hello</p>')
el=a.querySelector("main")
def check(name, fn):
    try:
        print(name, repr(fn())[:120])
    except Exception as e:
        print(name,type(e).__name__,str(e)[:80])
check("layout", lambda:el.getBoundingClientRect().width)
check("cssFloat",lambda:el.style.cssFloat)
check("computed",lambda:a.defaultView.getComputedStyle(el).width)
check("importNode",lambda:b.importNode(el,True).outerHTML)
check("adoptNode",lambda:b.adoptNode(el).ownerDocument is b)
check("adoptedStyleSheets",lambda:a.adoptedStyleSheets)
check("xpath",lambda:a.evaluate("//main",a,None,0,None))
check("onattribute",lambda:el.onclick)
check("treewalker",lambda:a.createTreeWalker(el,0xffffffff,lambda node:1))
check("boxQuads",lambda:el.getBoxQuads())
check("window.scrollX",lambda:a.defaultView.scrollX)
check("detached",lambda:DOMParser().parseFromString("<main/>","text/html").defaultView)
records=[]
obs=a.defaultView.MutationObserver(lambda items,src:records.extend(items))
obs.observe(el,{"attributes":True})
el.id="result"
print("records before checkpoint",len(records))
a.checkpoint()
print("records after checkpoint",len(records))
obs.disconnect()
check("drag", lambda:a.defaultView.DataTransfer().files)
check("animation ready", lambda:el.animate([{"opacity":0},{"opacity":1}],100).ready)
check("getSelection",lambda:a.getSelection().rangeCount)
check("multi-document observer",lambda:MutationObserver(lambda *args:None).observe(el,{"attributes":True}))

first = Document("<p>one</p>")
second = Document("<p>two</p>")
for constructor in [MutationObserver, first.defaultView.MutationObserver]:
    try:
        observer = constructor(lambda *args: None)
        observer.observe(first.body, {"attributes": True})
        first.body.id = 'ok'
        print('records', len(observer.takeRecords()))
        observer.disconnect()
    except Exception as error:
        print(type(error).__name__, str(error))
