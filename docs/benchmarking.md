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

## Process-level trial interface

The study uses a separate executable built with LEXER_BENCHMARKS. For example, run `build/comparisons/lexer_trial benchmarks/datasets/inventory.ml auto borrow`. It accepts an input file, backend and mode. A nonzero exit invalidates the entire output. The trial reads the file, obtains an untimed scalar count for sizing, and runs the selected mode three times. The third iteration is the warm observation. First-iteration timing reflects a process that has already read and counted the input.

Modes include count, spans (ownership transfer), copy (lvalue input), copy_only (string construction alone), borrow (offset output), exact (oracle-sized reservation), heuristic (one record per four bytes plus EOF), linear (explicit default vocabulary), owning and arena. Both owning modes add a vector of copied PMR strings to the spans. They differ in whether the vector and its strings use the new/delete resource or a monotonic resource. The timer includes scanner setup and result construction. Release time is recorded separately after verification. Loading includes file opening and allocation. Peak RSS is sampled before full verification and includes warm-ups and input preparation.

The driver checks ordered token metadata, source slices, EOF and structured diagnostics against the scalar result outside timing. Count mode additionally checks all counts against that result. The baseline build uses the archived implementation with the same trial driver. Its public API omits capacity, so that field is missing.

Allocation measurements now count successful ordinary, array and aligned C++ allocation requests, including upstream PMR requests. Counts exclude C malloc, allocator rounding, pre-existing capacity and operating system mappings. Historical pilot data used ordinary scalar new only. Hardware events run independently with enabled/running scaling. Counter windows include clock reads and some ioctl overhead. Empty event cells indicate unavailable measurements.

The inventory and decoder samples are original MiniLang examples under the repository MIT licence. They model reconciliation and input decoding. The application workload concatenates seeded selections from these examples. The synthetic generator retains the pilot record shapes and uses Python's seeded random generator. Randomised records differ from the original C++ generator. Density settings describe record probabilities. Alignment cases keep a 96-byte stride and constant total size across offsets.

## Reproduce the blocked study

The original pilot above is archived separately. Use the following commands on Linux x86-64 with SSE2 and AVX2, Python 3.14, CMake, Ninja, GCC, Clang, Flex and re2c on PATH. A complete Git history is required for the baseline archive. The build script tests each variant. Choose an allowed CPU ID in place of 2 on hosts with a different affinity mask. Run on an idle machine and use a fresh output directory.

```sh
python3 -m venv build/plots
build/plots/bin/python -m pip install numpy==2.5.5 matplotlib==3.11.2
python3 benchmarks/scripts/build_study.py
python3 benchmarks/scripts/verify_corpus.py
python3 benchmarks/scripts/study.py --cpu 2 --out build/study/replication
build/plots/bin/python benchmarks/scripts/analyse.py build/study/replication
build/plots/bin/python benchmarks/scripts/figures.py build/study/replication
```

To replay analysis alone, substitute benchmarks/study for build/study/replication in the last two commands. The analysis verifies the randomised schedule and regenerates every input hash. It outputs per-case summaries and paired effects. Every effect uses control time divided by the named variant's time. For example, revision rows show archived speed relative to current speed. A noWord row below one indicates that removing the vector loop slowed recognition.

The measured revision is recorded in environment.json. Later commits add analysis, documentation and data. The pointwise bootstrap uses NumPy's default random generator with seed 20261215. Each of 10,000 draws samples five complete rounds with replacement. Each sampled round contributes all three observations. The variability plot uses the 5th and 95th percentiles as whisker limits and retains points outside them. The hardware plot uses logarithmic axes.

The study machine used one physical CPU. CPU 2 was pinned, with its SMT sibling still available to the OS. Temperature and instantaneous frequency are sampled before each process, outside the timer. The script records system load and leaves power management unchanged. [Protocol](../research/protocol.md) · [Study data](../benchmarks/study/)
