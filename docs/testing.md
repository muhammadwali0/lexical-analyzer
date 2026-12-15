# Correctness checks

The deterministic differential test uses seed 42 and exercises both recovery modes. It checks ordered, nonempty spans against the original bytes, a single trailing EOF at the physical end, and diagnostic coordinates. It then compares each enabled backend with the scalar result. The grammar suite uses explicit expectations for every supported operator and escape.

Run a bounded Clang fuzz campaign with Flex and re2c on PATH using

```sh
cmake -S . -B build/fuzz -G Ninja -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DLEXER_FUZZ=ON \
  -DLEXER_SANITIZERS=ON -DLEXER_COMPARISONS=ON
cmake --build build/fuzz --target fuzz_scan
mkdir -p build/fuzz/corpus
build/fuzz/fuzz_scan -seed=42 -max_total_time=30 \
  -artifact_prefix=build/fuzz/ build/fuzz/corpus fuzz/seeds
```

The first corpus directory receives discoveries. Start with an empty directory for a fresh run. Timing and corpus evolution can vary. Pass a saved artifact as the only positional argument to replay it. Omit the comparisons option to fuzz just the native scanners.

## Study checks

The oracle suite tests full-token acceptance with independent regular expressions. It checks 5,000 seeded numeric candidates and every byte with or without a preceding backslash inside each quote type. The test deliberately distinguishes rejection as a single literal from rejection as a sequence. The differential harness exercises native, explicitly available SIMD and enabled generated paths in both error modes. It also compares source-owning and offset-only outputs.

On Linux the bounds suite uses a protected successor page for suffixes of varying lengths. It tests rejection of a range larger than UINT32_MAX when a 64-bit address space and an anonymous mapping are available.

After building the study variants, run `python3 benchmarks/scripts/verify_corpus.py` to compare complete JSON output across the archived and current scalar and DFA implementations for all common-size workloads and seeds. The trial driver separately checks each measured variant against its build's scalar reference.

For local coverage, start with an unused build directory and run

```sh
cmake -S . -B build/study-coverage -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS=--coverage -DLEXER_BENCHMARKS=ON -DLEXER_COMPARISONS=ON
cmake --build build/study-coverage
ctest --test-dir build/study-coverage --output-on-failure
gcovr --filter src/ --filter cli/ --json-summary build/study-coverage/report.json \
  --print-summary build/study-coverage
```

Coverage percentages are specific to the build, compiler and filters. Generated sources, benchmark drivers and test code fall outside these filters.
