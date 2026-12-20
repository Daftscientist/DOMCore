"""Validate and measure identical document workloads in each client."""
import argparse
import importlib.metadata
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys
import tempfile
import time

from domcore import Window

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("--sdk", type=Path, required=True, help="extracted native SDK")
parser.add_argument("--runs", type=int, default=15)
parser.add_argument("--warmup", type=int, default=3)
parser.add_argument("--node", action="store_true", help="include jsdom and Chrome")
parser.add_argument("--output", type=Path, default=Path("results.json"))
args = parser.parse_args()
if args.runs < 1 or args.warmup < 0:
    parser.error("Invalid sample count")
sdk = args.sdk.resolve()
cases = []
for n in (16, 256, 1024):
    items = "".join(f'<article class="card" data-n="{i}"><b>item</b></article>' for i in range(n))
    source = f'''<!doctype html><style>body{{margin:0}}main{{display:grid;grid-template-columns:repeat(4,1fr)}}
        article{{height:20px;color:rgb(10, 20, 30)}}.wide{{grid-column:span 2}}
        @media(max-width:600px){{main{{grid-template-columns:1fr}}}}</style><main>{items}</main>'''
    for op, expected in {"parse": 4*n, "select": n//2, "edit": n//4, "serialize": len(items),
                         "xpath": n, "grid": 320*n, "reflow": 640, "style": n, "resize": 480}.items():
        cases.append(dict(op=op, n=n, expected=expected, html=source))


def workload(op, html):
    window = Window(html)
    doc = window.document
    main = doc.querySelector("main")
    if op == "parse":
        return len(main.textContent)
    if op == "select":
        return len(main.querySelectorAll("article.card:nth-child(even) > b"))
    if op == "edit":
        for item in main.querySelectorAll("article:nth-child(4n)"):
            item.className = "edited"
        return len(doc.querySelectorAll(".edited"))
    if op == "serialize":
        return len(main.innerHTML)
    if op == "xpath":
        return doc.evaluate("count(//article[@data-n])", doc).numberValue
    if op == "grid":
        return sum(x.getBoundingClientRect().width for x in doc.querySelectorAll("article"))
    if op == "style":
        return sum(window.getComputedStyle(x).color == "rgb(10, 20, 30)" for x in doc.querySelectorAll("article"))
    item = main.firstElementChild
    if item.getBoundingClientRect().width != 320:
        raise ValueError("initial layout")
    if op == "reflow":
        item.className = "wide"
    elif op == "resize":
        window.resizeTo(480, 720)
    return item.getBoundingClientRect().width


def measure(case):
    timings = []
    for i in range(args.warmup + args.runs):
        start = time.perf_counter_ns()
        value = workload(case["op"], case["html"])
        elapsed = (time.perf_counter_ns() - start) / 1e6
        if value != case["expected"]:
            raise ValueError((case["op"], value, case["expected"]))
        if i >= args.warmup:
            timings.append(elapsed)
    return timings


samples = {}
meta = dict(system=platform.platform(), python=sys.version.split()[0], domcore=importlib.metadata.version("domcore"),
            warmup=args.warmup, runs=args.runs)
with tempfile.TemporaryDirectory() as directory:
    binaries = {}
    for name, compiler, std in [("c", os.getenv("CC", "cc"), "c11"), ("cpp", os.getenv("CXX", "c++"), "c++17")]:
        binary = Path(directory) / name
        meta[name] = subprocess.check_output([compiler, "--version"], text=True).splitlines()[0]
        subprocess.run([compiler, "-x", "c" if name == "c" else "c++", "-std=" + std, "-O2",
                        str(here/"native.c"), "-I" + str(sdk/"include"), "-L" + str(sdk/"lib"),
                        "-Wl,-rpath," + str(sdk/"lib"), "-ldomcore", "-o", binary], check=True)
        binaries[name] = binary
    for case in cases:
        key = f'{case["op"]}-{case["n"]}'
        print(key, flush=True)
        samples[key] = {"python": measure(case)}
        for name, exe in binaries.items():
            out = subprocess.check_output([exe, case["op"], str(args.runs), str(args.warmup),
                                           str(case["expected"])], input=case["html"], text=True)
            samples[key][name] = [float(s) for s in out.split()]
args.output.write_text(json.dumps(dict(meta=meta, samples=samples), indent=2)+"\n")
if args.node:
    js = json.loads(subprocess.check_output(["node", here/"web.cjs"], text=True,
                       input=json.dumps(dict(cases=cases, warmup=args.warmup, runs=args.runs))))
    meta.update(js["meta"])
    for key in samples:
        samples[key].update(js["samples"][key])
for key, row in samples.items():
    for name, values in row.items():
        if len(values) != args.runs or not all(math.isfinite(v) and v >= 0 for v in values):
            raise ValueError((key, name))
args.output.write_text(json.dumps(dict(meta=meta, samples=samples), indent=2)+"\n")
names = ["python", "c", "cpp"] + (["jsdom", "chrome"] if args.node else [])
with args.output.with_suffix(".md").open("w") as report:
    print("# Warm process latency\n\nMedian / p95 in milliseconds. See [methodology](README.md).\n", file=report)
    print("| Case | " + " | ".join(names) + " |", file=report)
    print("| --- |" + " ---: |"*len(names), file=report)
    for key, row in samples.items():
        def cell(v):
            return f"{statistics.median(v):.2f} / {sorted(v)[math.ceil(.95*len(v))-1]:.2f}" if v else "—"
        print(f"| {key} | " + " | ".join(cell(row.get(n)) for n in names) + " |", file=report)
