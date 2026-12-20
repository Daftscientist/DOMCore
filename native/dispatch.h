// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
namespace DomCore {
void run(void (*)(void*), void*);
template<class F> void sync(F body)
{
    run([](void* ptr) { (*static_cast<F*>(ptr))(); }, &body);
}
}
