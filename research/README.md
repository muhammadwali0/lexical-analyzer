# MiniLang workload study

We measured 623 configurations in five randomised rounds with three seeds. Each process contributed one warm trial after two warm-ups. Comparisons pair identical input bytes within a round and seed. The public data includes 9,345 observations. [Experimental protocol](protocol.md) · [Reproduction](../docs/benchmarking.md#reproduce-the-blocked-study)

## Findings

- On the primary 128-byte identifier workload, AVX2 reached 11.83 times the scalar rate with a 95% round-bootstrap interval of 11.74–12.91. The four-byte control reached 1.26 times scalar. Both used span emission at a 64 KiB target.
- On the original MiniLang application examples, AVX2 reached 1.16 times scalar and 0.82 times DFA. On operators the AVX2/scalar ratio was 0.99 with interval 0.94–1.04. The archived DFA reached 135.36 MB/s on operators compared with 104.07 MB/s for the current DFA. Scalar rose from 31.95 to 64.11 MB/s on that workload.
- Replacing the vector identifier loop with its byte tail retained 7.5% of AVX2 throughput for 128-byte identifiers and 98.5% on the application mix. Compiling the application AVX2 path with Clang yielded 0.74 times the GCC rate. These are specific builds on one processor.
- On the identifier mix, exact reservation reduced median C++ allocation requests from 13 to one. The heuristic also used one call but requested 196,680 bytes compared with 30,996 for exact reservation. Adding owning strings with a monotonic resource reduced calls from 1,305 to 22 while increasing requested bytes from 258,275 to 277,748. The allocation hooks exclude C library allocations.

## Uncertainty

The study used an i7-8665U with turbo enabled. Median package temperature by round ranged from 95 to 96 °C. Of 623 cases, 345 had throughput coefficients of variation above 10%. The intervals resample five rounds and are coarse. Only the primary comparison had a pre-specified threshold. Other contrasts are exploratory. Synthetic distributions and two constructed programs limit generalisation. Shared validators limit the independence of scanner comparisons. The original pilot under benchmarks/results used a different measurement boundary.

[Environment](../benchmarks/study/environment.json) · [Raw trials](../benchmarks/study/trials.csv) · [Summaries](../benchmarks/study/summary.csv) · [Paired effects](../benchmarks/study/effects.csv) · [Figures](../benchmarks/study/figures)
