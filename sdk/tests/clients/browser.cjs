// The browser oracle uses the same inputs and output fixtures as the bindings.
const { chromium } = require("playwright-core");
const fs = require("node:fs");
const assert = require("node:assert/strict");
const read = name => fs.readFileSync(__dirname + "/../../../examples/fixtures/" + name, "utf8");
(async () => {
    const browser = await chromium.launch({ channel: "chrome" });
    try {
        const page = await browser.newPage({ viewport: {width: 1280, height: 720} });
        await page.setContent("<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>");
        const result = await page.evaluate(() => {
            const card = document.querySelector("article");
            const before = card.getBoundingClientRect().width;
            card.textContent = "Hello Leo";
            card.style.width = "320px";
            return [card.textContent, before, getComputedStyle(card).width, card.getBoundingClientRect().width];
        });
        assert.deepEqual(result, ["Hello Leo",640,"320px",320]);
        await page.setContent(read("catalog.html"));
        const links = await page.evaluate(() => {
            const r = document.evaluate("//article/a[@href]", document, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE);
            return Array.from({length:r.snapshotLength}, (_,i) => {
                const el = r.snapshotItem(i);
                return el.textContent + "\t" + el.getAttribute("href") + "\n";
            }).join("");
        });
        assert.equal(links, read("extract.txt"));
        let violations = "";
        for (const width of [375,768,1280]) {
            await page.setViewportSize({width,height:720});
            violations += await page.evaluate(() => Array.from(document.querySelectorAll("article")).map(article => {
                const rect = article.getBoundingClientRect();
                return rect.left < 0 || rect.right > innerWidth ? innerWidth+"px: #"+article.id+" overflows\n" : "";
            }).join(""));
        }
        assert.equal(violations, read("overflow.txt"));
        console.log("Chrome matched card, extract and overflow");
    } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exitCode=1;});
