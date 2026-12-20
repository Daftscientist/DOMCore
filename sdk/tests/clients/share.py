from concurrent.futures import ThreadPoolExecutor
from domcore import Window, DOMException

window = Window("<!doctype html><main style='width:64px'></main>")
doc = window.document
main = doc.querySelector("main")
assert doc.querySelector("aside") is None
assert window.DOMPoint(10, 20).w == 1


def edit(i):
    item = doc.querySelector("main")
    assert item is main
    key = f"data-w{i}"
    for n in range(20):
        item.setAttribute(key, str(n))
        assert item.getAttribute(key) == str(n)
        assert item.getBoundingClientRect().width == 64
        try:
            doc.querySelector("[")
        except DOMException as exc:
            assert exc.name == "SyntaxError"
        else:
            raise AssertionError("invalid selector accepted")


with ThreadPoolExecutor(6) as pool:
    list(pool.map(edit, range(6)))
sub = doc.createElement("span")
sub.textContent = "Hello"
main.appendChild(sub)
del doc, window, sub
print(main.textContent, main.getAttribute("data-w5"), int(main.getBoundingClientRect().width))
