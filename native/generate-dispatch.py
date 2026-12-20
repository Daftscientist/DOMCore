"""Generate synchronous entry points from the shipped headers at configure time."""
from pathlib import Path
import re
import sys

native = Path(__file__).resolve().parent
dst = Path(sys.argv[1])
headers = sorted((native / "margen/generated/margen").glob("*.h"))
decls = []
for h in headers + [native / "margen/include/margen/abi.h"]:
    src = re.sub(r'/\*.*?\*/', '', h.read_text(), flags=re.S)
    for ret, name, params in re.findall(r'^MARGEN_API ([\w *]+?) (margen_\w+)\((.*?)\);', src, re.M):
        if h.name == "abi.h" and name not in ("margen_init_document_thread", "margen_drain_release_queue", "margen_set_last_error"):
            continue
        args = [] if params in ("void", "") else [p.split()[-1] for p in params.split(",")]
        decls.append((ret, name, params, args))
src = re.sub(r'//[^\n]*', '', (native / "domcore.h").read_text())
src += "\nint dc_resolve(int type, void* ptr);"
for ret, name, params in re.findall(r'^([\w *]+?) (dc_\w+)\(([^;]*)\);', src, re.M):
    args, typed = [], []
    for i, p in enumerate(re.split(r',\s*(?![^()]*\))', params)):
        if p.endswith("*") or p in ("int", "size_t"):
            p += f" arg{i}"
        typed.append(p)
        args.append("emit" if "(*emit)" in p else p.split()[-1])
    decls.append((ret, name, ", ".join(typed), args))
assert len(decls) > 2600
renames = ["#pragma once"]
code = ['#include "dispatch.h"', '#include "domcore.h"', '#include <string>']
code += [f'#include "margen/{h.name}"' for h in headers]
code += ['extern "C" {']
for ret, name, params, args in decls:
    renames.append(f'#define {name} impl_{name}')
    code += [f'{ret} impl_{name}({params});',
             f'__attribute__((visibility("default"))) {ret} {name}({params}) {{']
    call = f'impl_{name}({", ".join(args)})'
    if name == "dc_media":
        code += ['static thread_local std::string buffer; std::string copy; bool valid = false;',
                 f'DomCore::sync([&] {{ if (auto* ptr = {call}) {{ copy = ptr; valid = true; }} }});',
                 'buffer = std::move(copy); return valid ? buffer.c_str() : nullptr;']
    elif ret == 'void':
        code += [f'DomCore::sync([&] {{ {call}; }});']
    else:
        code += [f'{ret} dcResult {{}}; DomCore::sync([&] {{ dcResult = {call}; }}); return dcResult;']
    code += ['}']
code.append('}')
for path, data in [(dst/'rename-domcore.h', renames), (dst/'entrypoints.cpp', code)]:
    text = '\n'.join(data) + '\n'
    if not path.exists() or path.read_text() != text:
        path.write_text(text)
