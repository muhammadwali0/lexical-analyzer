# Contributing to MiniLang

Build with CMake 3.25 or newer, Ninja and a recent GCC or Clang. Run these checks from the repository root.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
git ls-files -z '*.cpp' '*.hpp' | xargs -0 clang-format --dry-run --Werror
clang-tidy -p build/debug src/*/*.cpp cli/main.cpp
```

CI pins clang-format 22.1.5. The sanitizer preset uses Clang. Follow the [testing guide](docs/testing.md) for fuzzing and the [comparison build](docs/architecture.md#generated-reference-scanners) for the optional generators.

For a grammar change, update the specification, every applicable recognizer and the expected token and diagnostic tests. Include a minimal reproducer for bug fixes. Keep generated scanner sources and fuzz discoveries in the build directory. Commit a minimized regression case when a discovery exposes a bug.

For performance changes, record compiler flags, hardware and workload, compare equivalent outputs, and supply repeated measurements with variability. Explain the scope of the result in the pull request. See the [benchmark protocol](docs/benchmarking.md).

## Releases

Maintainers should check the project version in CMakeLists.txt and update the changelog before tagging a release. Pushing a version tag such as v0.2.0 runs CI and publishes the tested Linux archive and SHA-256 checksum through GitHub Releases.
