// SPDX-License-Identifier: LGPL-2.1-or-later
const fs = require('node:fs'), idl = require('webidl2');
const path = require('node:path');
const root = path.dirname(require.resolve('@webref/idl'));
const api = JSON.parse(fs.readFileSync(process.argv[2]));
const definitions = [], includes = new Map();
for (const file of fs.readdirSync(root).filter(s => s.endsWith('.idl')).sort()) {
  const input = fs.readFileSync(path.join(root,file),'utf8');
  const source = input.match(/Source: .*?\((https?:\/\/[^\s)]+)\)\s*$/m)?.[1] || 'https://github.com/w3c/webref';
  for (const d of idl.parse(input)) {
    if (d.type === 'includes') {
      if (!includes.has(d.includes)) includes.set(d.includes,new Set());
      includes.get(d.includes).add(d.target);
    } else if (['interface','interface mixin','namespace'].includes(d.type)) {
      definitions.push({d, spec:file.slice(0,-4), source});
    }
  }
}
const rows = [['Spec','Interface','Name','Kind','Python surface','Declaration','Defined on','Source']];
const owners = new Map();
for (const {d,spec,source} of definitions) {
  const targets = d.type === 'interface mixin' ? includes.get(d.name) || [] : [d.name];
  for (const name of targets) {
    if (!d.partial && d.type !== 'interface mixin') owners.set(name,[spec, name, d.inheritance || '', api[name]?'exported':'absent', source]);
    for (const m of d.members) {
      const key = m.type === 'constructor' ? 'constructor' : m.name;
      if (!key || !['constructor','attribute','operation','const'].includes(m.type)) continue;
      const got = Object.hasOwn(api[name] || {},key) ? api[name][key] : undefined;
      const kind = m.type === 'attribute' ? (m.readonly ? 'readonly' : 'writable') : m.type;
      const ok = {readonly:['r','rw'],writable:['rw'],operation:['method'],const:['constant'],constructor:['constructor']}[kind];
      const status = !api[name]?'interface absent':!got?'name absent':!ok.includes(got)?'shape differs':'name and kind match';
      rows.push([spec,name,key,kind,status,idl.write([m]).replace(/\/\/[^\n]*/g,'').replace(/\s+/g,' ').trim(),d.name,source]);
    }
  }
}
function save(file, data) {
  fs.writeFileSync(file, data.map(r=>r.map(s=>'"'+s.replaceAll('"','""')+'"').join(',')).join('\n')+'\n');
}
save('members.csv',rows);
save('interfaces.csv',[['Spec','Interface','Parent','Python class','Source'], ...owners.values()]);
console.log(root,owners.size, rows.length-1);
const focus = new Set(['html','dom','cssom','cssom-view','geometry','resize-observer','intersection-observer','svg','selection-api','web-animations']);
save('document-apis.csv',rows.filter((row,i)=>!i || focus.has(row[0])));
const summary = [['Spec','Named declarations','Name and kind match','Name absent','Interface absent','Shape differs']];
for (const spec of [...new Set(rows.slice(1).map(r=>r[0]))]) {
  const subset = rows.filter(r=>r[0]===spec);
  summary.push([spec,String(subset.length),...['name and kind match','name absent','interface absent','shape differs'].map(status=>String(subset.filter(r=>r[4]===status).length))]);
}
save('summary.csv',summary);
