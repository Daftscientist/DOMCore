// SPDX-License-Identifier: LGPL-2.1-or-later
'use strict';
const invoke = require('./domcore.node');
const schema = require('./clients.json');
const raw = new WeakMap();
const cache = new Map();
const clean = new FinalizationRegistry(key => {
    if (!cache.get(key)?.deref()) cache.delete(key);
});
const types = {Window: class Window {
    constructor(html = '', {width=1280, height=720, devicePixelRatio=1} = {}) {
        return wrap('Window', invoke(0, null, String(html), width, height, devicePixelRatio));
    }
}};
for (const [name] of schema) {
    if (!types[name]) types[name] = {[name]: class {
        constructor() { throw new TypeError('Use a Window'); }
    }}[name];
}
function wrap(type, handle) {
    if (!handle) return null;
    const key = type + ':' + handle.key;
    const prior = cache.get(key)?.deref();
    if (prior) return prior;
    const obj = Object.create(types[type].prototype);
    raw.set(obj, handle);
    if (type === "Window") {
        // Both new window.DOMParser() and window.DOMParser() bind to this realm.
        for (const name of ["DOMParser","DOMPoint","DOMMatrix","CSSStyleSheet","Document"]) {
            const create = obj[name];
            const factory = function(...args) { return create.apply(obj, args); };
            factory.prototype = types[name].prototype;
            Object.defineProperty(obj, name, {value: factory});
        }
    }
    cache.set(key, new WeakRef(obj));
    clean.register(obj, key);
    return obj;
}
schema.forEach(([cls, name, kind, result, inputs], op) => {
    if (!op) return;
    const proto = types[cls].prototype;
    const fn = function(...args) {
        if (!raw.has(this)) throw new TypeError('Illegal invocation');
        if (name === "DOMPoint") args = [args[0] ?? 0, args[1] ?? 0];
        if (name === "getAttribute" && args.length && !this.hasAttribute(args[0])) return null;
        const params = inputs.map((t,i) => {
            if (i >= args.length) throw new TypeError('Missing argument to ' + name);
            if (types[t]) {
                if (!(args[i] instanceof types[t])) throw new TypeError('Expected ' + t);
                return raw.get(args[i]);
            }
            if (t === "string") return String(args[i]);
            if (t === 'bool') return +!!args[i];
            return Number(args[i]);
        });
        const value = invoke(op, raw.get(this), ...params);
        if (result === 'void') return;
        if (result === 'bool') return !!value;
        if (types[result]) {
            const obj = wrap(result, value);
            return result === 'Node' && obj ? obj.asElement() || obj : obj;
        }
        return value;
    };
    if (kind) Object.defineProperty(proto, name, {configurable:true, enumerable:true,
        [kind === 'setter' ? 'set' : 'get']: fn});
    else Object.defineProperty(proto, name, {value: fn, configurable:true, writable:true});
});
for (const [key, css] of Object.entries(require('./css.json'))) {
    Object.defineProperty(types.CSSStyleDeclaration.prototype, key, {
        get() { return this.getPropertyValue(css); },
        set(value) { this.setProperty(css, value); }
    });
}
for (const k of ['NodeList','HTMLCollection','DOMRectList','CSSRuleList','StyleSheetList']) {
    types[k].prototype[Symbol.iterator] = function* () {
        for (let i=0; i<this.length; ++i) yield this.item(i);
    };
}
exports.Window = types.Window;
