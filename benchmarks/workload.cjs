const fs = require('node:fs');
const {performance} = require('node:perf_hooks');
const {JSDOM} = require('jsdom');
const {chromium} = require('playwright-core');
const html = fs.readFileSync('input.html', 'utf8');

function edit({doc, source, layout}) {
  doc ??= layout ? document : new DOMParser().parseFromString(source, 'text/html');
  const rows = doc.querySelectorAll('main > article.card');
  if (rows.length !== 500) throw Error('selector count');
  for (let i = 0; i < 500; i += 10) rows[i].textContent = 'changed';
  if (rows[490].outerHTML !== '<article class="card">changed</article>') throw Error('serialization');
  if (layout && Array.from(rows).reduce((sum, el) => sum + el.getBoundingClientRect().width, 0) !== 160000)
    throw Error('layout');
}

async function measure(name, task) {
  const times = [];
  for (let i = 0; i < 55; i++) {
    const start = performance.now();
    await task();
    if (i >= 5) times.push(performance.now() - start);
  }
  fs.writeFileSync(name + '.json', JSON.stringify(times));
  times.sort((a,b) => a-b);
  console.log(name, (times[24]+times[25])/2, times[47]);
}

async function main() {
  console.log(process.version, require('jsdom/package.json').version, require('playwright-core/package.json').version);
  await measure('jsdom-0', () => {
    const {window} = new JSDOM(html);
    try { edit({doc:window.document}); } finally { window.close(); }
  });
  const browser = await chromium.launch({channel:'chrome', headless:true});
  try {
    console.log(browser.version());
    const page = await browser.newPage({viewport:{width:1280,height:720}});
    await measure('chrome-0', () => page.evaluate(edit, {source:html, layout:false}));
    await measure('chrome-1', async () => {
      await page.setContent(html);
      await page.evaluate(edit, {layout:true});
    });
  } finally { await browser.close(); }
}
main().catch(e => {console.error(e); process.exitCode = 1;});
