# Reproducing the benchmark

Run on Linux with GCC, Ninja, Flex, re2c and Python. The scripts overwrite the result files.

```sh
cmake -S . -B build/comparisons -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DLEXER_COMPARISONS=ON -DLEXER_BENCHMARKS=ON
cmake --build build/comparisons
ctest --test-dir build/comparisons --output-on-failure
python3 benchmarks/scripts/run.py build/comparisons
python3 -m venv build/plots
build/plots/bin/pip install matplotlib==3.11.2
build/plots/bin/python benchmarks/scripts/report.py
```

Each process handles one dataset, size, backend and output mode. Input generation uses mt19937 seeded with 42 and appends whole records until reaching the byte target. The mixed dataset targets 1 KiB, 64 KiB and 1 MiB. Seven other distributions target 64 KiB. The runner shuffles case order with seed 42. Each process checks counts against scalar, warms up twice and measures seven times. Input preparation occurs before timing. Trials use a steady clock and include scanner initialization and output destruction. Rates include EOF. Summary columns are medians with inclusive quartile spread for throughput.

Count mode counts tokens, keywords and errors without formatting diagnostics. Spans mode moves the input into a result and retains tokens and structured errors. The scalar reserved variant uses the exact token count from an untimed pass as an optimistic capacity hint. Owning adds a second vector with copied lexemes to spans. The latter two experiments isolate capacity growth and the incremental cost of materialization. Count versus spans also includes source destruction and diagnostic formatting differences.

Linux perf_event_open measures user-space cycles and instructions per byte, total branches, branch misses and cache misses. Counts scale by enabled versus running time. Empty fields indicate unavailable counters. Very short intervals include counter control and clock overhead. Peak KiB is process high-water RSS including setup and launcher effects. Allocation totals cover ordinary scalar C++ operator new requests inside the timed region. Flex uses additional C allocations outside this count. Compare allocation modes within scalar only.
