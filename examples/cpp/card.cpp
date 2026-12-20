#include <domcore/dom.hpp>
#include <iostream>

int main()
{
    domcore::Window window(R"(<!doctype html>
        <style>body { margin: 0 } article { width: 50% }</style>
        <article>Hello</article>)");
    auto card = window.document.querySelector("article");
    if (!card) return 1;
    auto before = card.getBoundingClientRect().width;
    card.textContent = "Hello Leo";
    card.style.width = "320px";
    std::cout << before << "px -> " << card.getBoundingClientRect().width << "px\n";
}
