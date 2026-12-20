const { Window } = require("domcore");

const window = new Window(`<!doctype html>
    <style>body{margin:0}article{width:50%}</style>
    <article>Hello</article>`);
const card = window.document.querySelector("article");
if (!card) throw new Error("Missing article");
const before = card.getBoundingClientRect().width;
card.textContent = "Hello Leo";
card.style.width = "320px";
console.log(`${before}px -> ${window.getComputedStyle(card).width}`);
