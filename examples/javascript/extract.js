const { Window } = require("domcore");
const { readFileSync } = require("node:fs");

const window = new Window(readFileSync(0, "utf8"));
const links = window.document.evaluate("//article/a[@href]");
for (let i = 0; i < links.snapshotLength; i++) {
    const link = links.snapshotItem(i);
    if (link && "getAttribute" in link)
        console.log(link.textContent + "\t" + link.getAttribute("href"));
}
