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
