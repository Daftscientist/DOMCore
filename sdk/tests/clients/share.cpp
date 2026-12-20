#include <domcore/dom.hpp>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>

int main()
{
    domcore::Element retained;
    {
        domcore::Window window("<!doctype html><main></main>");
        auto doc = window.document;
        auto detached = window.DOMParser().parseFromString("<p>hello</p>", "text/html");
        assert(detached.querySelector("p").textContent() == "hello");
        auto sheet = window.CSSStyleSheet();
        sheet.replaceSync("main { width: 64px }");
        doc.setAdoptedStyleSheets({sheet});
        assert(doc.adoptedStyleSheets().at(0) == sheet);
        retained = doc.querySelector("main");
        assert(!doc.querySelector("aside"));
        assert(window.DOMPoint(10, 20).w() == 1);
        std::vector<std::thread> workers;
        for (int i = 0; i < 6; ++i) {
            workers.emplace_back([doc, retained, i] {
                auto item = doc.querySelector("main");
                assert(item == retained);
                auto key = "data-w" + std::to_string(i);
                for (int n = 0; n < 20; ++n) {
                    item.setAttribute(key, std::to_string(n));
                    assert(item.getAttribute(key) == std::to_string(n));
                    assert(item.getBoundingClientRect().width() == 64);
                    try {
                        doc.querySelector("[");
                        assert(false);
                    } catch (const domcore::DOMException& e) {
                        assert(e.code != 0);
                    }
                }
            });
        }
        for (auto& worker : workers) worker.join();
        auto sub = doc.createElement("span");
        sub.setTextContent("Hello");
        retained.appendChild(sub);
    }
    std::cout << retained.textContent() << " " << retained.getAttribute("data-w5")
              << " " << retained.getBoundingClientRect().width() << "\n";
}
