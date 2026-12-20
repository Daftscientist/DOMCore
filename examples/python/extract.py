"""Convert article links in an HTML document to a two-column list."""
import sys
from domcore import Window

window = Window(sys.stdin.read())
doc = window.document
links = doc.evaluate("//article/a[@href]", doc, None, window.XPathResult.ORDERED_NODE_SNAPSHOT_TYPE)
for i in range(links.snapshotLength):
    link = links.snapshotItem(i)
    print(link.textContent, link.getAttribute("href"), sep="\t")
