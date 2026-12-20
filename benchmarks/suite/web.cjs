const {JSDOM} = require("jsdom");
const {chromium} = require("playwright-core");

function measure({op, doc, win}) {
  doc ??= document;
  win ??= window;
  const main = doc.querySelector("main");
  switch (op) {
    case "parse": return main.textContent.length;
    case "serialize": return main.innerHTML.length;
    case "select": return main.querySelectorAll("article.card:nth-child(even) > b").length;
    case "edit":
      for (const el of main.querySelectorAll("article:nth-child(4n)")) el.className = "edited";
      return doc.querySelectorAll(".edited").length;
    case "xpath": return doc.evaluate("count(//article[@data-n])", doc, null, 0, null).numberValue;
    case "grid": return Array.from(doc.querySelectorAll("article")).reduce((n, el) => n + el.getBoundingClientRect().width, 0);
    case "style": return Array.from(doc.querySelectorAll("article")).filter(el => win.getComputedStyle(el).color === "rgb(10, 20, 30)").length;
    case "reflow":
      if (main.firstElementChild.getBoundingClientRect().width !== 320) throw Error("initial width");
      main.firstElementChild.className = "wide";
      return main.firstElementChild.getBoundingClientRect().width;
    case "resize": return main.firstElementChild.getBoundingClientRect().width;
    default: throw Error(op);
  }
}

async function run() {
  let input = "";
  process.stdin.setEncoding("utf8");
  for await (const chunk of process.stdin) input += chunk;
  const {cases, runs, warmup} = JSON.parse(input);
  const browser = await chromium.launch({channel:"chrome", headless:true});
  const meta = {chrome:browser.version(), node:process.version, jsdom:require("jsdom/package.json").version,
                playwright:require("playwright-core/package.json").version};
  const samples = {};
  const initial = {width:1280, height:720};
  try {
    const page = await browser.newPage({viewport:initial});
    for (const {op, n, expected, html} of cases) {
      const key = op + "-" + n;
      await page.setViewportSize(initial);
      samples[key] = {};
      for (const engine of ["jsdom", "chrome"]) {
        if (engine === "jsdom" && ["resize", "reflow", "grid"].includes(op)) continue;
        const times = samples[key][engine] = [];
        for (let i = -warmup; i < runs; i++) {
          if (op === "resize") await page.setViewportSize(initial);
          const start = performance.now();
          let value;
          if (engine === "jsdom") {
            const {window} = new JSDOM(html);
            try { value = measure({op, doc:window.document, win:window}); }
            finally { window.close(); }
          } else {
            await page.setContent(html);
            if (op === "resize") {
              const before = await page.evaluate(measure, {op});
              if (before !== 320) throw Error("initial width");
              await page.setViewportSize({width:480, height:720});
            }
            value = await page.evaluate(measure, {op});
          }
          const elapsed = performance.now() - start;
          if (value !== expected) throw Error([engine, key, expected, value].join(" "));
          if (i >= 0) times.push(elapsed);
        }
      }
    }
  } finally { await browser.close(); }
  process.stdout.write(JSON.stringify({meta, samples}));
}
run().catch(error => {console.error(error); process.exitCode = 1;});
