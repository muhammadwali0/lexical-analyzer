"""Build and test all variants from the repository root. Requires Linux x86-64."""
import json
from pathlib import Path
import subprocess

BASELINE = "b303a1c1f1e0f1fc2b0fc91f31234b265c775438"
BUILD = Path("build/study")
RUNS = ["Word", "Digit", "Space", "Line", "Block", "String"]
VARIANTS = {
    "baseline": [], "gcc": [], "compact": ["-DLEXER_COMPRESSED_DFA=ON"],
    "clang": [], "gcc23": ["-DLEXER_USE_CXX26=OFF"],
    "gccO2": ["-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG"],
    "native": ["-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG -march=native"],
    **{"no" + run: ["-DLEXER_SCALAR_RUN=" + run] for run in RUNS},
}


def execute(*args):
    subprocess.run(args, check=True)


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    archive = BUILD / "original"
    archive.mkdir(exist_ok=True)
    execute("git", "archive", "-o", BUILD / "source.tar", BASELINE)
    execute("tar", "-xf", BUILD / "source.tar", "-C", archive)
    for name, flags in VARIANTS.items():
        dest = BUILD / name
        compiler = "clang++" if name == "clang" else "g++"
        original = name == "baseline"
        source = archive if original else Path(".")
        execute("cmake", "-S", source, "-B", dest, "-G", "Ninja",
                "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                "-DLEXER_COMPARISONS=ON", "-DLEXER_BENCHMARKS=ON",
                "-DCMAKE_CXX_COMPILER=" + compiler, *flags)
        execute("cmake", "--build", dest, "-j3")
        execute("ctest", "--test-dir", dest, "--output-on-failure")
        if original:
            command = [compiler, "-std=c++2c", "-O3", "-DNDEBUG", "-DLEXER_BASELINE",
                       "-DLEXER_COMPARISONS", "-I" + str(archive / "include"),
                       "benchmarks/trial.cpp", str(dest / "libminilang.a"),
                       "-o", str(dest / "lexer_trial")]
            execute(*command)
            (dest / "driver.json").write_text(json.dumps(command))
        execute(dest / "lexer_trial", "benchmarks/datasets/decoder.ml", "dfa", "spans")


if __name__ == "__main__":
    build()
