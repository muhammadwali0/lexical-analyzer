# MiniLang experimental protocol

Recorded before the study run. The archived pilot and development microbenchmarks informed these choices. This is an internal protocol for a single-host replication and extension. It has no external preregistration.

## Questions and expectations

1. Which workloads favour SIMD over scalar and DFA? The primary contrast is AVX2 versus current scalar for 128-byte identifiers with spans. Predict a median paired speedup above 1.10. The short-token control uses four-byte identifiers.
2. How does the ratio change with lengths, distribution, alignment and size? Examine discontinuities around 16 and 32 bytes. Expect a smaller advantage on escape-heavy strings because only the first raw run is accelerated.
3. Do instructions, cycles, branch behaviour and cache events track elapsed time? Expect fewer branch misses per byte on ambiguous operators with the DFA than with the archived scalar search. Hardware events are descriptive.
4. How do copying, ownership and storage affect costs? Expect fewer allocation calls with exact capacity and with borrowed input versus lvalue copying. Compare ordinary and monotonic resource string copies on equal token spans.
5. How do Flex and re2c compare under common emission and validation? Expect the ranking to vary across workloads. Include mutable input setup in Flex measurements.
6. What changes with one optimisation removed? Disable a single class of vector loop at a time. Measure direct versus compressed DFA tables, default versus explicit keyword lists, and reservation changes separately.
7. How sensitive are results to compiler, optimisation, language mode and target? Compare GCC and Clang at O3, GCC O2, GCC C++23 and GCC native tuning against portable GCC O3 C++2c. Compare explicit SSE2, AVX2 and runtime selection on the same processor.

Only the primary contrast receives a directional decision. Treat the rest as exploratory estimates. A new run uses different seeds from the pilot but shares the host and code lineage. No cross-machine inference is intended.

## Prior work and rationale

Directly coded scanner generation predates this study. Bumbulis and Cowan describe generation from regular expressions. Flex also exposes equivalence classes for shrinking tables. These motivate separately varying the automaton representation and measuring generator integration overhead. [RE2C paper](https://doi.org/10.1145/176454.176487) · [Flex manual](https://westes.github.io/flex/manual-single.html)

Bolfa studied SIMD tokenisation of C. Langdale and Lemire used SIMD for structural discovery in JSON. Here the first delimiter ends a vector run, and scalar validation resumes inside the same token. Experiments vary the frequency of those boundaries. This comparison makes no priority claim. [Bolfa, TU Delft, 2024](https://repository.tudelft.nl/file/File_0dd21f86-ee80-49e2-b4d1-bdb56f84f265) · [Langdale and Lemire](https://doi.org/10.1007/s00778-019-00578-5)

Locality and allocation policy can change memory behaviour independently of the scanner algorithm. Chilimbi, Hill and Larus investigated layout for pointer-based structures. Berger, Zorn and McKinley examined custom allocation including regions. Their settings differ from contiguous token vectors. We therefore measure capacity, requests and process high-water memory separately. [Layout](https://doi.org/10.1145/301618.301633) · [Allocation](https://doi.org/10.1145/582419.582421) · [C++ monotonic resource](https://eel.is/c++draft/mem.res.monotonic.buffer)

Kalibera and Jones motivate separating sources of variation across repetitions. Mytkowicz and colleagues demonstrate bias from seemingly incidental setup choices. This design repeats processes, randomises order and reports compiler sensitivity. It does not sample independent link layouts or hosts. [Replication](https://doi.org/10.1145/2464157.2464160) · [Measurement bias](https://doi.org/10.1145/1508244.1508275)

## Design

The executable specification is [study.py](../benchmarks/scripts/study.py). A configuration is a workload, target byte size, build, backend and output mode. The matrix has 623 configurations, each measured in five rounds at seeds 17, 271 and 4099. Each of 1,470 blocks pairs variants on the same bytes within a round and seed. The block order within rounds and process order within blocks are shuffled using seed 20261215. Fixed records repeat across seeds. Those repetitions measure process variation only.

All common comparisons use a 64 KiB target. Isolated distributions include fixed and variable identifier content, prefixes, comments, whitespace, escapes and malformed input. Relative offsets 0–31 use equal-length records with a stride divisible by 32. Record the actual buffer address modulo 32. Density values are probabilities per generated record. Application inputs are original MiniLang examples distributed with the project. The scaling subset uses complete records to reach 1, 4, 16, 64 and 256 KiB and 1 and 4 MiB. Block comments also reach 16, 64 and 128 MiB. Limiting large cases to sparse output bounds memory for the full validation pass. No real-world source population is sampled.

Build the original scanner at b303a1c1f1e0f1fc2b0fc91f31234b265c775438 from a Git archive. Link the same driver against that library for scalar and DFA. Compare only common APIs. Changes across revisions include shared code and compilation layout. Use single-factor builds for narrower attribution. All builds must pass CTest. Record build flags, compiler and generator versions, Git hashes and SHA-256 of each input.

## Timing and validation

Wait for local fuzz and build jobs to finish. Run sequentially with affinity inherited from a driver pinned to logical CPU 2. Record governor, turbo setting, machine, load, current frequency and package temperature when readable. Leave system policies unchanged. Each fresh process loads a file, makes a scalar counting pass, then measures three invocations. The first is a first-invocation indicator after setup. Only the third contributes to the primary analysis. This gives 9,345 warm observations. File loading, validation and teardown are separate. Full stream equality, EOF, ordered spans, lexeme bytes and diagnostics must pass outside timing. Any mismatch invalidates the run pending diagnosis. [Measurement boundaries](../docs/benchmarking.md)

Compute decimal MB/s, tokens/s including EOF, wall and CPU seconds, cycles and instructions per byte, branch instructions and misses per byte, missed branches divided by branches, cache and L1D read misses, C++ allocation requests and bytes, retained span capacity and peak RSS. Treat unavailable counters as missing. Scale multiplexed counts by enabled/running time. Brief trials are vulnerable to timer resolution and counter-window overhead. RSS includes process setup and allocator reuse. [Linux counter interface](https://man7.org/linux/man-pages/man2/perf_event_open.2.html)

## Analysis rules

Report sample size, median, arithmetic mean, sample standard deviation, inclusive IQR, median absolute deviation and coefficient of variation. Pair by workload, size, round and seed. The effect is the median of per-pair elapsed-time ratios (control divided by treatment). Use current scalar spans as the default control, matching count mode for count comparisons. Also compare selected single-factor variants against their otherwise matching build, storage alternatives against spans and arena against ordinary owning copies. Source copy alone is a cost measurement.

Use a percentile bootstrap with 10,000 replicates and fixed seed 20261215, resampling whole rounds with replacement, preserving all three seed pairs per sampled round. Report pointwise 95% intervals. With five rounds these intervals are coarse and conditional on the selected input set. Require the primary interval's lower endpoint to exceed 1.10 to support the practical threshold. Avoid family-wide significance claims and post hoc filtering. Keep all valid observations. Contrast early and late rounds, first and warm measurements, and examine thermal and frequency changes. Show unusually variable or negative results. Report coverage gaps and any deviations alongside results.

### Pre-run instrumentation check

A launcher smoke check returned the same 18,076 KiB high-water reading for all 13 tiny trials using getrusage. The study therefore reads VmHWM from /proc/self/status for the current executable, before building the validation oracle. This kernel estimate has limited precision. The driver leaves the cell empty when unavailable. [Linux process status documentation](https://man7.org/linux/man-pages/man5/proc_pid_status.5.html)
