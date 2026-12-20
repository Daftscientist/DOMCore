"""Run inside the environment containing the installed wheel."""
from importlib.metadata import version
import json
import platform
import statistics
import time
from pathlib import Path
import domcore

html = ("<!doctype html><style>body{margin:0}main{display:grid;grid-template-columns:repeat(4,1fr)}"
        "article{height:20px}</style><main>" + "".join(
        f'<article class="card"><b>item {i}</b></article>' for i in range(500)) + "</main>")
Path("input.html").write_text(html)


def run(layout):
    window = domcore.Window(html if layout else "", width=1280, height=720)
    doc = window.document if layout else window.DOMParser().parseFromString(html, "text/html")
    rows = doc.querySelectorAll("main > article.card")
    if len(rows) != 500:
        raise ValueError("selector count")
    for i in range(0, 500, 10):
        rows[i].textContent = "changed"
    if rows[490].outerHTML != '<article class="card">changed</article>':
        raise ValueError("serialization")
    if layout:
        if sum(row.getBoundingClientRect().width for row in rows) != 160000:
            raise ValueError("layout")


print("Python", platform.python_version(), "DOMCore", version("domcore"))
for layout in (False, True):
    samples = []
    for i in range(55):
        start = time.perf_counter_ns()
        run(layout)
        if i >= 5:
            samples.append((time.perf_counter_ns() - start) / 1e6)
    print("layout" if layout else "dom", statistics.median(samples), sorted(samples)[47])
    Path(f"domcore-{int(layout)}.json").write_text(json.dumps(samples))
