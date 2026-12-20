#include "input.hpp"

int main()
{
    auto window = read_window();
    auto links = window.document.evaluate("//article/a[@href]");
    for (size_t i = 0; i < links.snapshotLength(); ++i) {
        auto link = links.snapshotItem(i).asElement();
        std::cout << link.textContent() << '\t' << link.getAttribute("href") << '\n';
    }
}
