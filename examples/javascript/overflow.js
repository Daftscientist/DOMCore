const { Window } = require("domcore");
const { readFileSync } = require("node:fs");

const window = new Window(readFileSync(0, "utf8"));
const articles = window.document.querySelectorAll("article");
for (const width of [375, 768, 1280]) {
    window.resizeTo(width, 720);
    for (const article of articles) {
        if (!("getBoundingClientRect" in article)) continue;
        const box = article.getBoundingClientRect();
        if (box.left < 0 || box.right > width)
            console.log(`${width}px: #${article.id} overflows`);
    }
}
