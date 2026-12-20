from domcore import Window

window = Window("<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>")
card = window.document.querySelector("article")
before = card.getBoundingClientRect().width
card.textContent = "Hello Leo"
card.style.width = "320px"
print(f"{before:g}px -> {window.getComputedStyle(card).width}")
