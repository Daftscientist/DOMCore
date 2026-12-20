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

js,go,rs= (out/k for k in ('node','go','rust'))
for d in (js,go,rs/'src'):d.mkdir(parents=True,exist_ok=True)
shutil.copy(src/'index.js',js)
shutil.copy(out/'clients.json',js)
shutil.copy(src/'bridge.h',go)
version=re.search(r'^version = "(.*?)"',(root/'pyproject.toml').read_text(),re.M)[1]
(js/'package.json').write_text(json.dumps(dict(name='domcore',version=version,main='index.js',types='index.d.ts',os=['linux'],cpu=['x64'],private=True)))
(go/'go.mod').write_text('module github.com/Daftscientist/DOMCore/go\n\ngo 1.22\n')
(rs/'Cargo.toml').write_text(f'[package]\nname="domcore"\nversion="{version}"\nedition="2021"\npublish=false\n')
(rs/'build.rs').write_text('fn main(){println!("cargo:rustc-link-search=native={}",env!("CARGO_MANIFEST_DIR"));println!("cargo:rustc-link-lib=clients");}\n')
css = {re.sub('-([a-z])', lambda m:m[1].upper(),k):k for k in data['css']['properties']
       if re.fullmatch('[a-z][a-z0-9-]*',k) and k!='float'}
(js/'css.json').write_text(json.dumps(css))
rust = [(src/'lib.rs').read_text()]
golang = [(src/'dom.go').read_text()]
ts = []
def snake(s):
    s=re.sub('([A-Z]+)([A-Z][a-z])',r'\1_\2',s)
    v=re.sub('([a-z0-9])([A-Z])',r'\1_\2',s).lower()
    return v+'_' if v in ('type','match','as','loop','move','ref','box','self') else v
def upper(s):return s[0].upper()+s[1:]
rt={'string':'String','bool':'bool','int':'i32','uint':'u32','number':'f64','void':'()'}
gt={'string':'string','bool':'bool','int':'int32','uint':'uint32','number':'float64'}
tt={'string':'string','bool':'boolean','int':'number','uint':'number','number':'number','void':'void'}
for cls in classes:
    rust.append(f'#[derive(Clone,Debug,PartialEq)] pub struct {cls}(Arc<Handle>);\nimpl {cls} {{')
    golang.append(f'type {cls} struct {{h *handle}}\nfunc(o *{cls}) Equal(v *{cls})bool{{return o!=nil && v!=nil && o.h.identity()==v.h.identity()}}')
    ts.append(f'export {"class" if cls=="Window" else "interface"} {cls} {{')
    if cls=='Window':
        ts.append('constructor(html?:string,options?:{width?:number;height?:number;devicePixelRatio?:number});')
        rust.append('pub fn new(html:&str)->Result<Self,String>{Self::with_viewport(html,1280,720,1.)}')
        golang.append('func NewWindow(html string)(*Window,error){return NewWindowWithViewport(html,1280,720,1)}')
    if cls=='CSSStyleDeclaration':
        ts.extend(f'{key}:string;' for key in css if (cls,key,'getter') not in ops)
    if cls in ('NodeList','HTMLCollection','DOMRectList','CSSRuleList','StyleSheetList'):
        ts.append('[Symbol.iterator](): IterableIterator<'+('Element | Node' if cls=='NodeList' else ops[cls,'item',''][1])+'>;')
    for idx,(owner,name,role,ret,args) in enumerate(schema):
        if cls!=owner:continue
        nullable=name in ('querySelector','getElementById','closest','item','snapshotItem','asElement',
            'firstChild','lastChild','parentNode','parentElement','previousSibling','nextSibling',
            'firstElementChild','lastElementChild','nextElementSibling','previousElementSibling','ownerDocument') and ret in classes
        if cls=='Window' and name in ('DOMPoint','DOMParser','DOMMatrix','CSSStyleSheet','Document'):
            params='x?:number,y?:number' if name=='DOMPoint' else ''
            ts.append(f'readonly {name}: {{new({params}):{name}; ({params}):{name}}};')
        elif idx and role!='setter':
            field = name if role else name+'('+','.join(f'a{i}:{tt.get(t,t)}' for i,t in enumerate(args))+')'
            if role and (cls,name,'setter') not in ops: field='readonly '+field
            result='Node | Element' if ret=='Node' else tt.get(ret,ret)
            ts.append(field+':'+result+(' | null' if nullable or name=='getAttribute' else '')+';')
        meth = ('set'+upper(name) if role=='setter' else name)
        if name=='Document' and cls=='Window': meth='newDocument'
        rn=snake(meth) if idx else 'with_viewport'
        gn=upper(meth) if idx else 'NewWindowWithViewport'
        rp=['&self'] if idx else []
        gp=[]
        ra=[];ga=[]
        for i,t in enumerate(args):
            a=f'a{i}'
            rp.append(f'{a}: '+('&str' if t=='string' else rt.get(t,'&'+t)))
            gp.append(f'{a} '+gt.get(t,'*'+t))
            ra.append(f'Arg::handle(&{a}.0)' if t in classes else f'Arg::string({a})' if t=='string' else f'Arg::num({a} as u8 as f64)' if t=='bool' else f'Arg::num({a} as f64)')
            ga.append(a+'.h' if t in classes else a if t in ('bool','string') else 'float64('+a+')')
        rtype=rt.get(ret,ret)
        if nullable:rtype='Option<'+rtype+'>'
        gtype=gt.get(ret,'*'+ret)
        rbody=f'let v=invoke({idx},'+('self.0.0' if idx else 'ptr::null_mut()')+',&['+','.join(ra)+'])?;'
        gcall=f'invoke({idx},'+','.join((['o.h'] if idx else ['nil'])+ga)+')'
        if ret in classes:
            rexpr=f'{ret}(v.handle()?)'
            if nullable:rexpr='if v.object.is_null(){None}else{Some('+rexpr+')}'
            gbody=f'v,e:={gcall};if e!=nil || v.object==nil {{return nil,e}};return &{ret}{{own(v.object)}},nil'
        elif ret=='void':
            rexpr='()';rbody=rbody.replace('let v=','')
            gbody=f'_,e:={gcall};return e'
        else:
            rexpr='v.string()' if ret=='string' else 'v.number!=0.' if ret=='bool' else 'v.number as '+rtype
            gexpr='take(v)' if ret=='string' else 'v.number!=0' if ret=='bool' else gtype+'(v.number)'
            gbody=f'v,e:={gcall};if e!=nil {{var zero {gtype};return zero,e}}; return {gexpr},nil'
        rust.append(f'pub fn {rn}({",".join(rp)})->Result<{rtype},String>{{{rbody}Ok({rexpr})}}')
        golang.append('func '+(f'(o *{cls}) ' if idx else '')+gn+'('+','.join(gp)+')'+('error' if ret=='void' else f'({gtype},error)')+'{'+gbody+'}')
    ts.append('}')
    rust.append('}')
(js/'index.d.ts').write_text('\n'.join(ts))
(go/'domcore.go').write_text('\n'.join(golang))
(rs/'src/lib.rs').write_text('\n'.join(rust))
