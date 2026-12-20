#include "input.hpp"

int main()
{
    auto window = read_window();
    auto articles = window.document.querySelectorAll("article");
    for (int width : {375, 768, 1280}) {
        window.resizeTo(width, 720);
        for (auto node : articles) {
            auto article = node.asElement();
            auto box = article.getBoundingClientRect();
            if (box.left() < 0 || box.right() > width)
                std::cout << width << "px: #" << article.id() << " overflows\n";
        }
    }
}
