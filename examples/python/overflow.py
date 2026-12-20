"""Report articles extending beyond the left or right edge at each size."""
import sys
from domcore import Window

window = Window(sys.stdin.read())
articles = window.document.querySelectorAll("article")
for width in (375, 768, 1280):
    window.resizeTo(width, 720)
    for article in articles:
        box = article.getBoundingClientRect()
        if box.left < 0 or box.right > width:
            print(f"{width}px: #{article.id} overflows")
