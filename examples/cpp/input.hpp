#pragma once
#include <domcore/dom.hpp>
#include <iostream>
#include <iterator>

inline domcore::Window read_window()
{
    return domcore::Window(std::string(std::istreambuf_iterator<char>{std::cin}, {}));
}
