import domcore as d,inspect,json,importlib.metadata
import domcore._web as w
assert importlib.metadata.version('domcore')=='0.2.0'
classes={}
for name,t in vars(d).items():
    if not inspect.isclass(t) or name.startswith('_') or t.__module__.split('.')[0]!='domcore': continue
    attrs={}
    for k in dir(t):
        if k.startswith('_'):continue
        v=inspect.getattr_static(t,k)
        attrs[k]=('rw' if v.fset else 'r') if isinstance(v,property) and v.fget else 'w' if isinstance(v,property) else 'method' if callable(getattr(t,k)) else 'constant'
    if (name,'constructor','') in w.operations or name in ['Document','DOMParser','Animation','KeyframeEffect']:attrs['constructor']='constructor'
    classes[name]=attrs
for k in ['innerWidth','innerHeight','devicePixelRatio']:classes['Window'][k]='r'
print(json.dumps(classes))
