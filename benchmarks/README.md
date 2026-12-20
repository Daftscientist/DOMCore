> For the current comparison, see the [multi-language benchmark suite](suite/README.md). The measurements below describe an earlier release.

# DOMCore 0.4.0 workload measurements

Benchmarked the 0.4.0 development build at 9d69afc before the final event listener and visibility changes. Median and p95 elapsed milliseconds per document, lower is faster. [Raw samples](samples.json) use suffix 0 for DOM and 1 for layout. These are warm-process measurements on one Ubuntu 24.04 x86-64 VM with an Intel Xeon E-2276G.

| Client | DOM median | DOM p95 | Layout median | Layout p95 |
| --- | ---: | ---: | ---: | ---: |
| DOMCore C ABI from C++17 | 1.10 | 1.40 | 12.02 | 22.73 |
| DOMCore Python 3.12.3 | 2.31 | 2.50 | 22.37 | 25.87 |
| Playwright Core 1.55.1 with Chrome 159.0.8154.58 | 2.59 | 3.98 | 9.14 | 17.83 |
| jsdom 26.1.0 | 28.81 | 39.39 | unavailable | unavailable |

The native client had the lowest median for editing a detached tree. Chrome had the lowest median for the layout workload. Reading 500 individual element rectangles from Python costs more than running a loop within Chrome. The native client also trails Chrome there. These comparisons include the different clients' boundary costs and document lifecycles.

## Workloads

- Every sample parses the same 500 articles, selects 500 matches, replaces the text of 50 and verifies the last edit through serialization.
- DOM uses detached DOMParser documents or a fresh jsdom window with close included. Layout uses a fresh DOMCore document or setContent on a reused Playwright page. It also reads every rectangle in a four-column grid at 1280 × 720 and verifies the widths sum to 160,000 CSS pixels. jsdom has no layout engine.
- Each client runs five discarded warmups and 50 timed samples per workload. p95 is the 48th sorted value. Node 18.19.1 runs both JS clients. Playwright uses one evaluate for the loop, including protocol overhead. DOMCore clients create and release documents per sample. Engine startup, browser launch, file reads and screenshots are excluded. Garbage collection and OS scheduling can affect individual samples. This is a single run per combination without isolation or randomized ordering.

## Run the current workloads

The current scripts use the Window API. For historical results use the scripts and binaries from the referenced revision. Use an empty working directory with the three workload files, Chrome, the extracted native SDK and an environment containing the matching wheel.

```sh
npm install --ignore-scripts jsdom@26.1.0 playwright-core@1.55.1
python workload.py
node workload.cjs
sdk="$PWD/domcore-0.5.0-ubuntu24.04-x86_64"
c++ -std=c++17 -O2 workload.cpp -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o workload
./workload
```

Python generates input.html for all clients. Each script writes its samples to JSON. The Chrome channel uses the local Chrome installation, so record its version with any new run.
