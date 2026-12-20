# Three document tasks

Each column uses the same inputs and expected output. Run these from the repository root after installing the [wheel](../README.md#build-and-install) and unpacking the [SDK](../docs/NATIVE.md).

| Task | Python | C11 | C++17 |
| --- | --- | --- | --- |
| Measure a card before and after editing CSS | [card.py](python/card.py) | [card.c](c/card.c) | [card.cpp](cpp/card.cpp) |
| Turn article links into tab-separated text | [extract.py](python/extract.py) | [extract.c](c/extract.c) | [extract.cpp](cpp/extract.cpp) |
| Find articles outside a mobile viewport | [overflow.py](python/overflow.py) | [overflow.c](c/overflow.c) | [overflow.cpp](cpp/overflow.cpp) |

```sh
sdk="$PWD/domcore-0.7.0-ubuntu24.04-x86_64"
for task in card extract overflow; do
    cc -std=c11 "examples/c/$task.c" -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o "$task-c"
    c++ -std=c++17 "examples/cpp/$task.cpp" -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o "$task-cpp"
    python "examples/python/$task.py" < examples/fixtures/catalog.html
    "./$task-c" < examples/fixtures/catalog.html
    "./$task-cpp" < examples/fixtures/catalog.html
done
```

The card uses built-in markup and prints `640px -> 320px`. The [catalog](fixtures/catalog.html) yields Atlas and Café guide with their relative links. The overflow check flags only `375px: #chart overflows`. Replace the fixture with your own HTML to check article elements at 375, 768 and 1280 CSS pixels.
