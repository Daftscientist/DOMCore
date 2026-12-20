#!/usr/bin/env python3
"""Run one suite through Python, C11 and C++17 using packaged SDK headers."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("archive", type=Path)
parser.add_argument("--check", action="store_true")
args = parser.parse_args()


def generate(sdk):
    headers = sorted((sdk / "include/margen").glob("*.h"))
    manifest = json.loads((sdk / "webapi.json").read_text())
    symbols = {m[3] for m in manifest[1]}
    yield '#include "domcore.h"'
    for h in headers:
        yield f'#include "margen/{h.name}"'
    yield '#ifdef __cplusplus\nextern "C" {\n#endif'
    found = set()
    for h in headers:
        text = re.sub(r'/\*.*?\*/', '', h.read_text(), flags=re.S)
        for result, name, params in re.findall(r'^MARGEN_API (\w+\*?) (margen_\w+)\((.*?)\);', text, re.M):
            if name not in symbols:
                continue
            found.add(name)
            names = [] if params in ("", "void") else [v.strip().split()[-1] for v in params.split(",")]
            call = f'{name}({", ".join(names)})'
            yield f'{result} test_{name}({params}) {{ {"return " if result != "void" else ""}{call}; }}'
    if found != symbols:
        raise RuntimeError(sorted(symbols - found))
    yield '#ifdef __cplusplus\n}\n#endif'
    print(f"Generated {len(found)} native operation calls", flush=True)


with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(["tar", "-xzf", args.archive.resolve(), "-C", tmp], check=True)
    sdk, = Path(tmp).glob("domcore-*")
    source = Path(tmp) / "relay.c"
    source.write_text("\n".join(generate(sdk)))
    for lang, compiler, std in (("python", None, None), ("c", os.getenv("CC", "cc"), "c11"),
                                ("c++", os.getenv("CXX", "c++"), "c++17")):
        print("Testing", lang, flush=True)
        cmd = [sys.executable, "-m", "pytest", "-q", str(root / "sdk/tests"), "--tb=short"]
        if args.check:
            cmd.append("--binding-report=check")
        if compiler:
            relay = Path(tmp) / f"{lang}.so"
            subprocess.run([compiler, "-x", lang, "-std=" + std, "-shared", "-fPIC", "-Werror",
                            "-I" + str(sdk / "include"), str(source), "-L" + str(sdk / "lib"),
                            "-Wl,-z,defs", "-Wl,-rpath," + str(sdk / "lib"), "-ldomcore",
                            "-o", str(relay)], check=True)
            cmd += ["--native-relay", str(relay)]
        subprocess.run(cmd, cwd=tmp, check=True)
    expected = {p.stem:p.read_text() for p in (sdk / "examples/fixtures").glob("*.txt")}
    expected["share"] = "Hello 19 64\n"
    fixture = (sdk / "examples/fixtures/catalog.html").read_bytes()
    for task, answer in expected.items():
        for lang, ext, compiler, std in [("python", "py", None, None), ("c", "c", os.getenv("CC", "cc"), "c11"),
                                        ("cpp", "cpp", os.getenv("DOMCORE_CLANGXX", "clang++-19"), "c++17")]:
            example = sdk / "examples" / lang / f"{task}.{ext}"
            if lang == "c":
                example = sdk / "tests/abi" / f"{task}.c"
            if task == "share":
                example = root / "sdk/tests/clients" / f"share.{ext}"
            run = [sys.executable, str(example)]
            if compiler:
                exe = Path(tmp) / f"{task}-{lang}"
                subprocess.run([compiler, "-std=" + std, "-pthread", *(["-fdeclspec"] if lang == "cpp" else []), "-I" + str(sdk / "include"), str(example),
                                "-L" + str(sdk / "lib"), "-Wl,-rpath," + str(sdk / "lib"),
                                "-ldomcore", "-o", str(exe)], check=True)
                run = [str(exe)]
            actual = subprocess.check_output(run, input=fixture, timeout=30, cwd=tmp).decode()
            if actual != answer:
                raise SystemExit(f"{task} {lang} expected {answer!r}, received {actual!r}")
        print(task, "matched in Python, C and C++")
