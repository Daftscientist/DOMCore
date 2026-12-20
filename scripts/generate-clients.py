"""Lower the shared IDL operations into typed Rust, Go, Node and TypeScript clients."""
from pathlib import Path
import sys, json, re, runpy, shutil
root = Path(__file__).resolve().parents[1]
out = Path(sys.argv[1]).resolve()
src = root/'sdk/bindings'
sys.argv[1] = str(out/'include/domcore')
data = runpy.run_path(str(root/'scripts/generate-native.py'))
handles, members, names, functions = (data[k] for k in ('handles','members','names','functions'))
classes = 'Window Document Element Node NodeList DOMRect DOMRectList DOMPoint DOMMatrix DOMPointReadOnly DOMMatrixReadOnly CSSStyleDeclaration CSSStyleSheet CSSRule CSSRuleList StyleSheet StyleSheetList DOMTokenList HTMLCollection DOMParser XPathResult Range Selection DocumentFragment Text Attr NamedNodeMap'.split()
basic = {'margen_str':'string','margen_string':'string','bool':'bool','void':'void','double':'number',
         'float':'number','int32_t':'int','uint32_t':'uint','uint16_t':'uint','int16_t':'int'}
ops = {}
def add(cls, name, role, ret, args, expression):
    key = cls,name,role
    if key in ops: return
    ops[key] = (len(ops),ret,args,expression)

add('Window','new','', 'Window',['string','int','int','number'],
    'Window(str(a[0]), number<int>(a[1].number), number<int>(a[2].number), a[3].number)')
add('Window','document','getter','Document',[],'o.document')
add('Window','resizeTo','','void',['int','int'],'o.resizeTo(number<int>(a[0].number), number<int>(a[1].number))')
add('Window','getComputedStyle','','CSSStyleDeclaration',['Element'],'o.getComputedStyle(as<Element>(a[0].object))')
add('Window','DOMPoint','','DOMPoint',['number','number'],'o.DOMPoint(a[0].number,a[1].number)')
for cls in ['DOMMatrix','CSSStyleSheet','DOMParser','Document']:
    add('Window',cls,'',cls,[],f'o.{cls}()')
add('DOMParser','parseFromString','','Document',['string','string'],'o.parseFromString(str(a[0]),std::string(str(a[1])).c_str())')
add('Document','evaluate','','XPathResult',['string'],'o.evaluate(std::string(str(a[0])).c_str())')
add('XPathResult','snapshotLength','getter','uint',[],'o.snapshotLength')
add('XPathResult','snapshotItem','','Node',['uint'],'o.snapshotItem(number<uint32_t>(a[0].number))')
add('Node','asElement','','Element',[],'o.asElement()')
add('Element','style','getter','CSSStyleDeclaration',[],'CSSStyleDeclaration(o.style)')
add('CSSStyleDeclaration','setProperty','','void',['string','string'],'o.setProperty(str(a[0]),str(a[1]))')
for cls in ['Element','Document','DocumentFragment']:
    add(cls,'appendChild','','Node',['Element'],'o.appendChild(as<Element>(a[0].object))')
for cls in classes:
    chain = []
    key = next((k for k,v in handles.items() if v[0]==cls),None)
    while key:
        chain.append(handles[key][0])
        key=handles[key][1]
    for owner in chain:
        for scope,name,role,symbol,status,output,optional,variadic,implicit in members:
            if scope!=owner or name=='constructor' or [owner,name] in data['statics'] or variadic: continue
            r, raw = functions[symbol]
            raw=raw.copy()
            if output: r=raw.pop()[:-1]
            elif status: r='void'
            ret=basic.get(r,names.get(r))
            if not ret or (ret not in classes and ret not in basic.values() and ret not in ['HTMLElement','HTMLHeadElement']): continue
            args, expr = [],[]
            for i in range(1+int(implicit),len(raw)):
                t=raw[i]
                if t=='margen_str': v=f'str(a[{len(args)}])'
                elif t in basic: v=f'number<{t}>(a[{len(args)}].number)'
                elif optional[i] and all(optional[i:len(raw)]): break
                else: args=None;break
                args.append(basic[t]);expr.append(v)
            if args is None or len(args)>4: continue
            call='o.'+name
            if role=='setter': call+=' = '+expr[0]
            if not role: call+='('+','.join(expr)+')'
            if ret in ('HTMLElement','HTMLHeadElement'):
                call='Element('+call+')';ret='Element'
            if role=='getter': call=f'o.read_{name}()'
            if r in names and names[r] in ('HTMLElement','HTMLHeadElement'):call='Element('+call+')'
            if name in ('switch','delete'):continue
            add(cls,name,role,ret,args,call)

calls=[]; schema=[]
for (cls,name,role),(idx,ret,args,call) in ops.items():
    setup=f'auto& o = as<{cls}>(self); ' if idx else ''
    action=f'{call}; return {{}};' if ret=='void' else f'return pack({call});'
    calls.append(f'case {idx}: {{ {setup}{action} }}')
    schema.append([cls,name,role,ret,args])
(out/'calls.inc').write_text('\n'.join(calls))
(out/'clients.json').write_text(json.dumps(schema,indent=None).replace('], ["','],\n["'))
print(len(ops),'shared operations')
