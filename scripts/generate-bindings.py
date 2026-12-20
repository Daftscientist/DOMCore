"""Extract the Python interface map and CFFI declarations from Margen's Web IDL output."""
import json
import re
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
base = root / 'native/margen'
headers = base / 'generated/margen'
out = root / 'sdk/domcore'
files = sorted(headers.glob('*.h'))
text = '\n'.join(p.read_text() for p in files)
source = '\n'.join(f'#include "{p.name}"' for p in files)
raw = subprocess.check_output(['cc', '-E', '-P', '-I', base/'include', '-I', headers, '-'],
                              input=source, text=True)
raw = raw[raw.index('uint32_t margen_abi_version'):]
raw = re.sub(r"static inline margen_str margen_str_from_cstr.*?^}", "", raw, flags=re.S|re.M)
raw = re.sub(r'static inline .*?\n?\{[^{}]*\}', '', raw, flags=re.S)
raw = re.sub(r'__attribute__\(\(visibility\("default"\)\)\)', '', raw)
raw = re.sub(r'\n\s*\n', '\n', raw)
(out/'webapi.h').write_text(raw)
classes = {}
for name, handle in re.findall(r'/\* (\w+): reference counting.*?\*/\s*MARGEN_API void (margen_\w+)_release\(', text):
    parent = re.search(r'MARGEN_INLINE (margen_\w+)\* '+handle+r'_as_\w+\(', text)
    classes[handle] = [name, parent[1] if parent else None]
constants = re.findall(r'#define MARGEN_\w+ \(\(\w+\)(\d+)\) /\* (\w+)\.(\w+) \*/', text)
enums = dict(re.findall(r'(MARGEN_\w+) = \d+,? /\* "([^"]*)" \*/', text))
defaults = {}
statics = []
members = []
for owner, declaration, role, result, symbol, params in re.findall(
        r'/\* (\w+)\.([^;\n]+);(?: \((getter|setter)\))?[^/]*?\*/\s*MARGEN_API (\w+\*?) (margen_\w+)\((.*?)\);', text):
    name = declaration.split()[-1] if role else re.search(r'(\w+)\(', declaration)[1]
    args = [] if params in ('void','') else re.split(r', (?!default:)',params)
    opts = ['optional' in arg for arg in args]
    if ' self' not in params and name != 'constructor':
        statics.append([owner, name])
    for index, arg in enumerate(args):
        match = re.search(r'default: (.*?) \*/', arg)
        if match:
            defaults[f'{symbol}:{index}'] = json.loads(match[1])
    members.append([owner, name, role, symbol, result=='margen_status',
                    params.endswith('* result'), opts, '...' in declaration,
                    params.startswith('margen_document* document')])
(out/'webapi.json').write_text(json.dumps([classes,members,constants,enums,defaults,statics],indent=None,separators=(',',':')).replace('],[','],\n['))
print(len(classes),'interfaces,',len(members),'members')
