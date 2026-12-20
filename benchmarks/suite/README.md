# What does a document job cost?

[Median and p95 by case](results.md) · [Raw samples and versions](results.json)

Each sample loads a fresh HTML fixture and performs one task. The runner validates the result before accepting a timing. Three warmups precede 15 samples per case. The fixtures contain 16, 256 or 1,024 articles. Tasks include parsing with a text read, a selector, class edits, serialization, XPath counting, grid measurement, forced relayout, computed color and viewport resize.

With 1,024 cards, Python took 18.31 ms median for parsing and reading text and 205.92 ms for loading and measuring every card. Playwright took 21.67 and 19.27 ms respectively. Repeated per-element calls cross the native thread boundary in DOMCore. Chrome runs the whole traversal inside one page evaluation. These are end-to-end client costs. The timings cannot isolate engine speed or attribute the difference to a single cause.

DOMCore opens a Window per sample. C and C++ compile the same native workload with explicit cleanup. Python uses normal object collection. jsdom creates and closes a window for each input. It has no layout engine, so its grid, reflow and resize cells are empty. Playwright reuses a running Chrome page and includes setContent and evaluation. Startup, network and browser launch are excluded. These sequential measurements on one Ubuntu 24.04 x86-64 VM (Xeon E-2276G) do not measure memory or parallel throughput. Tail estimates are sensitive to VM load and garbage collection.

## Repeat

Install the matching 0.6.0 wheel and unpack the native archive. Install Chrome stable, Node, a C11 compiler and a C++17 compiler. From the repository root run

```sh
npm install --prefix build/bench jsdom@26.1.0 playwright-core@1.55.1
export NODE_PATH="$PWD/build/bench/node_modules"
python benchmarks/suite/run.py --sdk domcore-0.6.0-ubuntu24.04-x86_64 --node --output build/results.json
```

Omit `--node` to run only DOMCore clients. Compare the same client and workload on your deployment hardware before choosing an integration.
